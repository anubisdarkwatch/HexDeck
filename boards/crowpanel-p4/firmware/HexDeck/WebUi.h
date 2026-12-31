#pragma once
// Web UI (prototype): shows this HEXDECK's screen in a browser and takes taps
// from it. Off until the user turns it on, and off again after a restart.
//
// Not joined to a network, the HEXDECK opens one of its own with a password. On
// a network it is served there. A key that is new each time it is turned on is
// part of the link; without it there is no picture and no tap. The connection
// is plain HTTP, so whoever knows the Wi-Fi password could listen in.
//
// The board header says where the picture is: webPixels(w,h,turn), RGB565; turn
// is the rotation (1 or 3) of a panel that stands upright, or 0.
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "Live.h"
#include "WebPage.h"
namespace webui {
enum class Mode : uint8_t { Off, Own, Joined };
struct Tap { int16_t x, y; };                  // in the 1280 x 720 of the artwork
inline live::Queue<Tap,8> taps;
inline Mode mode=Mode::Off;
inline const char *problem="";
inline char name[24]="", pass[12]="", key[12]="", host[20]="";     // host: the address without http://
inline std::atomic<uint32_t> seenAt{0};        // when a browser last took a picture
inline bool on() { return mode!=Mode::Off; }
inline bool next(int &x,int &y) { Tap t; if (!on() || !taps.take(t)) return false; x=t.x; y=t.y; return true; }
inline bool watched(uint32_t now) { return on() && seenAt && now-seenAt<5000; }
// "x y", as the page sends it.
inline bool parse(const char *s,Tap &t) {
    int x,y; char more;
    if (sscanf(s,"%d %d%c",&x,&y,&more)!=2 || x<0 || x>=1280 || y<0 || y>=720) return false;
    t={int16_t(x),int16_t(y)};
    return true;
}
// Letters and digits that cannot be mistaken for each other. random: 32 bits each time.
template<class Random> void word(char *out,int n,Random random) {
    constexpr char set[]="abcdefghjkmnpqrstuvwxyz23456789";
    for (;n--;) { uint32_t r; do r=random()&31; while (r>=sizeof(set)-1); *out++=set[r]; }
    *out=0;
}
}
#ifdef ARDUINO
#include <WiFi.h>
#include <esp_http_server.h>
#include <esp_random.h>
#include <driver/jpeg_encode.h>
#include "Radio.h"
namespace webui {
inline httpd_handle_t server=nullptr;
inline jpeg_encoder_handle_t encoder=nullptr;
inline uint8_t *raw=nullptr, *packed=nullptr;
inline size_t rawSize=0, packedSize=0;
inline uint32_t lostAt=0;

inline esp_err_t refuse(httpd_req_t *r,const char *status,const char *text) {
    httpd_resp_set_status(r,status); httpd_resp_set_type(r,"text/plain");
    return httpd_resp_sendstr(r,text);
}
// The address must be ours, so a website cannot reach this under its own name.
inline bool local(httpd_req_t *r) {
    char v[40];
    return httpd_req_get_hdr_value_str(r,"Host",v,sizeof(v))==ESP_OK && !strcmp(v,host);
}
inline bool known(httpd_req_t *r) {
    char v[16]; size_t n=sizeof(v);
    return local(r) && httpd_req_get_cookie_val(r,"hexdeck",v,&n)==ESP_OK && !strcmp(v,key);
}
inline esp_err_t page(httpd_req_t *r) {
    char q[40]="", k[16]="";
    const bool link=local(r) && httpd_req_get_url_query_str(r,q,sizeof(q))==ESP_OK && httpd_query_key_value(q,"k",k,sizeof(k))==ESP_OK && !strcmp(k,key);
    if (!link && !known(r)) return refuse(r,"403 Forbidden","Scan the code on the HEXDECK screen, or type the whole link.");
    char cookie[80];
    snprintf(cookie,sizeof(cookie),"hexdeck=%s; Path=/; HttpOnly; SameSite=Strict",key);
    httpd_resp_set_hdr(r,"Set-Cookie",cookie);
    httpd_resp_set_type(r,"text/html");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    httpd_resp_set_hdr(r,"X-Frame-Options","DENY");
    httpd_resp_set_hdr(r,"Referrer-Policy","no-referrer");
    return httpd_resp_send(r,Page,sizeof(Page)-1);
}
inline esp_err_t frame(httpd_req_t *r) {
    if (!known(r)) return refuse(r,"403 Forbidden","no");
    int w=0,h=0,turn=0;
    const uint16_t *from=webPixels(w,h,turn);
    if (!from || size_t(w*h*2)>rawSize) return refuse(r,"503 Service Unavailable","no picture");
    memcpy(raw,from,w*h*2);
    jpeg_encode_cfg_t c{};
    c.width=w; c.height=h; c.src_type=JPEG_ENCODE_IN_FORMAT_RGB565;
    c.sub_sample=JPEG_DOWN_SAMPLING_YUV422; c.image_quality=60;
    uint32_t size=0;
    if (jpeg_encoder_process(encoder,&c,raw,w*h*2,packed,packedSize,&size)!=ESP_OK || !size) return refuse(r,"503 Service Unavailable","no picture");
    seenAt=millis();
    char t[4]; snprintf(t,sizeof(t),"%d",turn);
    httpd_resp_set_type(r,"image/jpeg");
    httpd_resp_set_hdr(r,"X-Turn",t);
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    return httpd_resp_send(r,reinterpret_cast<const char*>(packed),size);
}
inline esp_err_t tapped(httpd_req_t *r) {
    char v[24]="";
    // Another website's page cannot send this header.
    if (!known(r) || httpd_req_get_hdr_value_str(r,"X-HexDeck",v,sizeof(v))!=ESP_OK) return refuse(r,"403 Forbidden","no");
    if (!r->content_len || r->content_len>=sizeof(v)) return refuse(r,"400 Bad Request","no");
    size_t have=0;
    while (have<r->content_len) { int n=httpd_req_recv(r,v+have,r->content_len-have); if (n<=0) return ESP_FAIL; have+=n; }
    v[have]=0;
    Tap t;
    if (!parse(v,t)) return refuse(r,"400 Bad Request","no");
    taps.put(t);
    return httpd_resp_sendstr(r,"ok");
}
inline void release() {
    if (server) { httpd_stop(server); server=nullptr; }
    if (encoder) { jpeg_del_encoder_engine(encoder); encoder=nullptr; }
    free(raw); free(packed); raw=packed=nullptr;
}
inline void stop() {
    release();
    if (mode==Mode::Own) WiFi.softAPdisconnect(true);
    mode=Mode::Off; seenAt=0; key[0]=0;
}
inline bool fail(const char *why) { release(); WiFi.softAPdisconnect(true); mode=Mode::Off; problem=why; return false; }
// pass holds the password of the own network. Call from the UI task.
inline bool start() {
    if (on()) return true;
    problem="";
    if (!radio::station()) { problem="The Wi-Fi chip did not start."; return false; }
    word(key,8,esp_random);
    int w=0,h=0,turn=0; webPixels(w,h,turn);
    jpeg_encode_memory_alloc_cfg_t in{}, out{};
    in.buffer_direction=JPEG_ENC_ALLOC_INPUT_BUFFER; out.buffer_direction=JPEG_ENC_ALLOC_OUTPUT_BUFFER;
    raw=static_cast<uint8_t*>(jpeg_alloc_encoder_mem(w*h*2,&in,&rawSize));
    packed=static_cast<uint8_t*>(jpeg_alloc_encoder_mem(512*1024,&out,&packedSize));
    jpeg_encode_engine_cfg_t e{}; e.timeout_ms=200;
    if (!raw || !packed || jpeg_new_encoder_engine(&e,&encoder)!=ESP_OK) { encoder=nullptr; return fail("Could not start the picture encoder."); }
    if (WiFi.status()==WL_CONNECTED && uint32_t(WiFi.localIP())) {
        snprintf(name,sizeof(name),"%s",WiFi.SSID().c_str());
        snprintf(host,sizeof(host),"%s",WiFi.localIP().toString().c_str());
        mode=Mode::Joined;
    } else {
        uint8_t mac[6]; WiFi.macAddress(mac);
        snprintf(name,sizeof(name),"HEXDECK-%02X%02X",mac[4],mac[5]);
        if (!WiFi.softAP(name,pass,6,0,2)) return fail("Could not open the Wi-Fi network.");
        snprintf(host,sizeof(host),"%s",WiFi.softAPIP().toString().c_str());
        mode=Mode::Own;
    }
    httpd_config_t c=HTTPD_DEFAULT_CONFIG();
    c.stack_size=8192; c.max_open_sockets=5; c.lru_purge_enable=true; c.recv_wait_timeout=3; c.send_wait_timeout=3;
    if (httpd_start(&server,&c)!=ESP_OK) { server=nullptr; return fail("Could not start the web server."); }
    const struct { const char *path; httpd_method_t method; esp_err_t (*handler)(httpd_req_t*); } list[]={{"/",HTTP_GET,page},{"/frame",HTTP_GET,frame},{"/tap",HTTP_POST,tapped}};
    for (auto &i:list) { httpd_uri_t u{}; u.uri=i.path; u.method=i.method; u.handler=i.handler; httpd_register_uri_handler(server,&u); }
    taps.clear(); seenAt=0; lostAt=0;
    return true;
}
// Call from loop(). On a joined network it ends with that network.
inline void tick(uint32_t now) {
    if (mode!=Mode::Joined) return;
    if (WiFi.status()==WL_CONNECTED) lostAt=0;
    else if (!lostAt) lostAt=now?now:1;
    else if (now-lostAt>20000) { stop(); problem="The Wi-Fi network was lost, so it turned off."; }
}
}
#endif
