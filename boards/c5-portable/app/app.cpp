// HEXDECK in a browser, with a portable C5 as its radio: the firmware's own
// main.cpp (ESP32-8048S043) on stand-ins for the hardware. See build.sh.
#include "main.cpp"
#include "Mirror.h"
// A frame from the C5.
void received(const uint8_t *p,size_t n) {
    if (!n) return;
    switch (p[0]) {
    case 'B': ble::heard(p,n); break;
    case 'w': case 'W': WiFi.heard(p,n); break;
    case 'L': airlink::words(p,n); break;
    case 'S': airlink::status(p,n); break;
    case 'D': mirror::begin(); break;
    }
}
// The WebSocket opened or closed. A new one starts with nothing asked for.
void connection(bool up) {
    if (up) ble::want(); else { mirror::end(); airlink::lost(); WiFi.lost(); }
}
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
EM_JS(void,js_draw,(const uint16_t *p,int top,int rows),{ Hex.draw(HEAPU16.subarray(p>>1,(p>>1)+1280*rows),top,rows); });
EM_JS(void,js_send,(const uint8_t *p,int n),{ Hex.send(HEAPU8.slice(p,p+n)); });
EM_JS(int,js_stored,(const char *k,char *to,int most),{ let v=null; try { v=localStorage.getItem("hexdeck."+UTF8ToString(k)); } catch(e) {} v=v||""; stringToUTF8(v,to,most); return v.length; });
EM_JS(void,js_store,(const char *k,const char *v),{ try { const key="hexdeck."+UTF8ToString(k), s=UTF8ToString(v); if (s) localStorage.setItem(key,s); else localStorage.removeItem(key); } catch(e) {} });
EM_JS(void,js_save,(const char *name,const char *text),{ Hex.save(UTF8ToString(name),UTF8ToString(text)); });
EM_JS(void,js_clock,(char *to,int n),{ const d=new Date(), p=v=>String(v).padStart(2,"0"); stringToUTF8(d.getFullYear()+"-"+p(d.getMonth()+1)+"-"+p(d.getDate())+" "+p(d.getHours())+":"+p(d.getMinutes())+":"+p(d.getSeconds()),to,n); });
namespace port {
double now() { return emscripten_get_now()+1000; }
void rest(int ms) { emscripten_sleep(ms); }
void draw(const uint16_t *c,int top,int rows) { js_draw(c,top,rows); }
void send(const uint8_t *p,size_t n) { js_send(p,int(n)); }
std::string stored(const char *k) { static char v[2048]; js_stored(k,v,sizeof(v)); return v; }
void store(const char *k,const std::string &v) { js_store(k,v.c_str()); }
void save(const char *name,const std::string &t) { js_save(name,t.c_str()); }
void clock(char *to,size_t n) { js_clock(to,int(n)); }
}
extern "C" {
EMSCRIPTEN_KEEPALIVE void app_touch(int x,int y) { touch(x,y); }
EMSCRIPTEN_KEEPALIVE void app_received(const uint8_t *p,int n) { received(p,n); }
EMSCRIPTEN_KEEPALIVE void app_connection(int up) { connection(up); }
}
int main() {
    srand(unsigned(emscripten_random()*2e9f));
    setup();
    for (;;) { loop(); mirror::tick(millis()); }
}
#endif
