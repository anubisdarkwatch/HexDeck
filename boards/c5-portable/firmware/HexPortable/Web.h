#pragma once
// The web server: the app's files, the first password, and one WebSocket.
// Requests run on the server's task. Frames from the browser wait for loop(),
// which also sends all frames to it.
#include <Arduino.h>
#include <esp_http_server.h>
#include <esp_random.h>
#include <sys/select.h>
#include <atomic>
#include <deque>
#include <mutex>
#include "App.h"
#include "Frames.h"
namespace web {
constexpr char Host[]="192.168.4.1";
inline httpd_handle_t server=nullptr;
inline std::atomic<int> client{-1};            // the socket of the browser in charge
inline std::atomic<bool> fresh{false};         // it is a new one
inline std::atomic<bool> own{false};           // the user has chosen a password
inline std::mutex guard;
inline std::deque<frames::Bytes> inbox;        // both under guard
inline char wanted[64]="";                     // the new password, for loop() to store
inline char tag[12]="";
inline char pass[17]="";                       // the ticket for the next WebSocket; the server's task only

inline esp_err_t refuse(httpd_req_t *r,const char *status,const char *text) {
    httpd_resp_set_status(r,status); httpd_resp_set_type(r,"text/plain");
    return httpd_resp_sendstr(r,text);
}
// Another website that is open on the phone must not reach this one, also not
// under a name of its own that points here.
inline bool local(httpd_req_t *r) {
    char v[48];
    return httpd_req_get_hdr_value_str(r,"Host",v,sizeof(v))==ESP_OK && !strcmp(v,Host);
}
struct Item { const uint8_t *data; size_t size; const char *type; };
constexpr Item items[]={{Page,sizeof(Page),"text/html"},{Script,sizeof(Script),"text/javascript"},{Program,sizeof(Program),"application/wasm"},{Setup,sizeof(Setup),"text/html"}};
inline esp_err_t file(httpd_req_t *r) {
    if (!local(r)) return refuse(r,"403 Forbidden","Open http://192.168.4.1");
    int which=int(intptr_t(r->user_ctx));
    if (!own) { if (which) return refuse(r,"403 Forbidden","Choose a password first."); which=3; }
    const Item &i=items[which];
    httpd_resp_set_type(r,i.type);
    httpd_resp_set_hdr(r,"Content-Encoding","gzip");
    httpd_resp_set_hdr(r,"X-Frame-Options","DENY");
    httpd_resp_set_hdr(r,"X-Content-Type-Options","nosniff");
    httpd_resp_set_hdr(r,"Connection","close");
    httpd_resp_set_hdr(r,"Cache-Control",which==3 || !which?"no-store":"no-cache");
    if (which==1 || which==2) {            // a kept page could show without the C5 being there
        char known[16]="";
        httpd_resp_set_hdr(r,"ETag",tag);
        if (httpd_req_get_hdr_value_str(r,"If-None-Match",known,sizeof(known))==ESP_OK && !strcmp(known,tag)) {
            httpd_resp_set_status(r,"304 Not Modified");
            return httpd_resp_send(r,nullptr,0);
        }
    }
    return httpd_resp_send(r,reinterpret_cast<const char*>(i.data),i.size);
}
inline esp_err_t password(httpd_req_t *r) {
    char v[72]="";
    // The header cannot be sent by another website's page.
    if (!local(r) || httpd_req_get_hdr_value_str(r,"X-HexDeck",v,sizeof(v))!=ESP_OK) return refuse(r,"403 Forbidden","no");
    if (own) return refuse(r,"403 Forbidden","already set");
    if (r->content_len>63) return refuse(r,"400 Bad Request","length");
    size_t have=0;
    while (have<r->content_len) { int n=httpd_req_recv(r,v+have,r->content_len-have); if (n<=0) return ESP_FAIL; have+=n; }
    v[have]=0;
    if (!frames::password(v)) return refuse(r,"400 Bad Request","characters");
    extern const char SetupPassword[];
    if (!strcmp(v,SetupPassword)) return refuse(r,"400 Bad Request","same");
    { std::lock_guard<std::mutex> lock(guard); strcpy(wanted,v); }
    memset(v,0,sizeof(v));
    return httpd_resp_sendstr(r,"ok");
}
// The page asks for a ticket and sends it as the first frame of its WebSocket.
// The server opens the WebSocket without asking us, so its headers cannot be
// checked. Another website can neither send this header nor read the answer.
inline esp_err_t ticket(httpd_req_t *r) {
    char v[8];
    if (!own || !local(r) || httpd_req_get_hdr_value_str(r,"X-HexDeck",v,sizeof(v))!=ESP_OK) return refuse(r,"403 Forbidden","no");
    snprintf(pass,sizeof(pass),"%08lx%08lx",(unsigned long)esp_random(),(unsigned long)esp_random());
    httpd_resp_set_type(r,"text/plain");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    httpd_resp_set_hdr(r,"Connection","close");
    return httpd_resp_sendstr(r,pass);
}
// This browser takes over.
inline void greet(int fd) {
    const int old=client.exchange(fd);
    if (old>=0 && old!=fd) {
        uint8_t bye[]={4000>>8,4000&255,'t','a','k','e','n'};
        httpd_ws_frame_t f{}; f.final=true; f.type=HTTPD_WS_TYPE_CLOSE; f.payload=bye; f.len=sizeof(bye);
        httpd_ws_send_frame_async(server,old,&f);
        httpd_sess_trigger_close(server,old);
    }
    { std::lock_guard<std::mutex> lock(guard); inbox.clear(); }
    fresh=true;
}
inline esp_err_t link(httpd_req_t *r) {
    const int fd=httpd_req_to_sockfd(r);
    if (r->method==HTTP_GET) return ESP_OK;    // older servers call this for the handshake, newer ones do not
    httpd_ws_frame_t f{};
    if (esp_err_t e=httpd_ws_recv_frame(r,&f,0)) return e;
    if (f.len>1024) return ESP_FAIL;
    frames::Bytes b(f.len);
    if (f.len) { f.payload=b.data(); if (esp_err_t e=httpd_ws_recv_frame(r,&f,f.len)) return e; }
    if (f.type!=HTTPD_WS_TYPE_BINARY || b.empty()) return ESP_OK;
    if (b[0]=='t') {
        if (!pass[0] || b.size()!=sizeof(pass) || memcmp(&b[1],pass,sizeof(pass)-1)) return ESP_FAIL;
        pass[0]=0; greet(fd);
        return ESP_OK;
    }
    if (fd!=client) return ESP_OK;
    std::lock_guard<std::mutex> lock(guard);
    if (inbox.size()<48) inbox.push_back(std::move(b));
    return ESP_OK;
}
inline void gone(httpd_handle_t,int fd) {      // a socket closes
    int me=fd;
    client.compare_exchange_strong(me,-1);
    close(fd);
}
inline bool begin() {
    uint32_t h=2166136261u;
    for (const Item &i:items) for (size_t k=0;k<i.size;++k) h=(h^i.data[k])*16777619u;
    snprintf(tag,sizeof(tag),"\"%08lx\"",(unsigned long)h);
    httpd_config_t c=HTTPD_DEFAULT_CONFIG();
    c.stack_size=8192; c.max_open_sockets=7; c.close_fn=gone;
    c.recv_wait_timeout=3; c.send_wait_timeout=8;
    c.keep_alive_enable=true; c.keep_alive_idle=5; c.keep_alive_interval=3; c.keep_alive_count=3;
    if (httpd_start(&server,&c)!=ESP_OK) return false;
    const char *paths[]={"/","/app.js","/app.wasm"};
    for (int i=0;i<3;++i) { httpd_uri_t u{}; u.uri=paths[i]; u.method=HTTP_GET; u.handler=file; u.user_ctx=reinterpret_cast<void*>(intptr_t(i)); httpd_register_uri_handler(server,&u); }
    httpd_uri_t p{}; p.uri="/password"; p.method=HTTP_POST; p.handler=password; httpd_register_uri_handler(server,&p);
    httpd_uri_t k{}; k.uri="/ticket"; k.method=HTTP_GET; k.handler=ticket; httpd_register_uri_handler(server,&k);
    httpd_uri_t w{}; w.uri="/link"; w.method=HTTP_GET; w.handler=link; w.is_websocket=true; httpd_register_uri_handler(server,&w);
    return true;
}
inline bool take(frames::Bytes &b) {
    std::lock_guard<std::mutex> lock(guard);
    if (inbox.empty()) return false;
    b=std::move(inbox.front()); inbox.pop_front();
    return true;
}
// Is the browser keeping up? If not, what can wait or be left out should not
// hold up loop(), or end the connection over a short gap in the Wi-Fi.
inline bool room() {
    const int fd=client;
    if (fd<0) return false;
    fd_set out; FD_ZERO(&out); FD_SET(fd,&out);
    timeval none{};
    return select(fd+1,nullptr,&out,nullptr,&none)==1;
}
inline void send(frames::Bytes &b) {
    const int fd=client;
    if (fd<0) return;
    httpd_ws_frame_t f{}; f.final=true; f.type=HTTPD_WS_TYPE_BINARY; f.payload=b.data(); f.len=b.size();
    if (httpd_ws_send_frame_async(server,fd,&f)!=ESP_OK) { int me=fd; client.compare_exchange_strong(me,-1); httpd_sess_trigger_close(server,fd); }
}
}
