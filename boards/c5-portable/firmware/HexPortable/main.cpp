// HEXDECK portable C5 (prototype). The C5 opens its own Wi-Fi network and serves
// the HEXDECK app; the browser that opens it is the screen. This side only does
// the radio work: surveys, Bluetooth adverts, and the links to up to three
// ordinary HEXDECK C5 scanners. It never joins or attacks anything.
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include "Radio.h"
#include "DualBand.h"
#include "AirLink.h"
#include "Frames.h"
#include "Web.h"
#include "Survey.h"
#include "Version.h"
#if defined(HEXPORTABLE_XIAO)
constexpr char Board[]="XIAO ESP32C5";
void led(uint8_t r,uint8_t g,uint8_t b) { digitalWrite(27,(r|g|b)?HIGH:LOW); }
void ledBegin() { pinMode(27,OUTPUT); }
#else
constexpr char Board[]="ESP32-C5";
void led(uint8_t r,uint8_t g,uint8_t b) { rgbLedWrite(27,r,g,b); }
void ledBegin() {}
#endif
namespace web { extern const char SetupPassword[]="hexdeck-setup"; }
constexpr int BootButton=28;
constexpr const char *Keys[]={"airlink","airlink2","airlink3"};
namespace air=dualband::air;
Preferences prefs;
char ssid[24], pass[64];
bool adverts=false;

void keep() {
    for (int i=0;i<air::Slots;++i) {
        auto &s=air::slots[i];
        if (s.paired) prefs.putBytes(Keys[i],&s.who,sizeof(s.who)); else prefs.remove(Keys[i]);
    }
}
void load() {
    for (int i=0;i<air::Slots;++i) {
        air::Scanner w{};
        auto &s=air::slots[i];
        s.paired=prefs.getBytes(Keys[i],&w,sizeof(w))==sizeof(w);
        w.name[sizeof(w.name)-1]=0;
        if (s.paired) s.who=w;
    }
}
void setup() {
    Serial.begin(115200);
    pinMode(BootButton,INPUT_PULLUP);
    ledBegin(); led(8,0,0);
    prefs.begin("hexportable",false);
    load();
    if (prefs.getString("pass",pass,sizeof(pass))>1 && frames::password(pass)) web::own=true;
    else strcpy(pass,web::SetupPassword);
    WiFi.persistent(false);
    WiFi.mode(WIFI_AP_STA);
    WiFi.setBandMode(WIFI_BAND_MODE_AUTO);
    uint8_t mac[6]; WiFi.softAPmacAddress(mac);
    snprintf(ssid,sizeof(ssid),"HEXDECK-%02X%02X",mac[4],mac[5]);
    const bool on=WiFi.softAP(ssid,pass,6,0,4);
    radio::begin(radio::bt);
    airlink::begin();
    const bool serving=web::begin();
    Serial.printf("HEXDECK portable %s on %s\nWi-Fi %s: %s\nServer: %s\n%s\n",HEXDECK_VERSION,Board,on?"network":"FAILED",ssid,serving?"http://192.168.4.1":"FAILED",
                  web::own?"Password: the one you chose. Hold BOOT for 5 seconds to forget it.":"First password: hexdeck-setup");
}
void command(const frames::Bytes &f) {
    switch (f[0]) {
    case 'b': adverts=f.size()>1 && f[1]; break;
    case 'w': survey::begin(f); break;
    case 'x': survey::halt(); break;
    case 'k': air::looking=f.size()>1 && f[1]; if (air::looking) { air::count=0; air::heard.clear(); } break;
    case 'p': if (frames::pair(f.data(),f.size())) keep(); break;
    case 'l':
        if (f.size()>2 && f.size()<200 && f[1]<air::Slots) {
            char line[200]; const size_t n=f.size()-2;
            memcpy(line,&f[2],n); line[n]=0;
            airlink::send(f[1],line);
        }
        break;
    }
}
void loop() {
    const uint32_t now=millis();
    static uint32_t statusAt=0, advertAt=0, pressedAt=0, restartAt=0;
    static bool served=false;
    if (web::fresh.exchange(false)) { adverts=air::looking=false; survey::halt(); statusAt=now-1000; served=true; for (auto &s:air::slots) s.tail=s.head.load(); }
    if (served && web::client<0) { served=false; adverts=air::looking=false; survey::halt(); }
    frames::Bytes f;
    for (int i=0;i<16 && web::take(f);++i) command(f);
    if (adverts) ble::listen(); else ble::unlisten();
    survey::tick(now);
    air::gather(now);
    airlink::tick(now,!survey::running,"Portable");
    // The scanners' lines, as they come.
    for (int i=0;i<air::Slots;++i) {
        auto &s=air::slots[i];
        if (s.head==s.tail) continue;
        f.assign({'L',uint8_t(i)});
        for (int c;f.size()<1200 && (c=s.read())>=0;) f.push_back(c);
        web::send(f);
    }
    if (now-advertAt>=100) {
        advertAt=now;
        ble::Heard h;
        f.assign({'B'});
        while (f.size()<1200 && ble::adverts.take(h)) frames::advert(f,h);
        if (f.size()>1) web::send(f);
    }
    if (now-statusAt>=1000) {
        statusAt=now;
        f=frames::status(); web::send(f);
        if (!web::own) led((now/1000)&1?16:0,0,0);      // red, blinking: waits for a password
        else if (web::client>=0) led(10,6,0);           // gold: a browser is here
        else led(4,0,0);
    }
    // A password was chosen: store it and start again with it.
    { std::lock_guard<std::mutex> lock(web::guard);
      if (web::wanted[0] && !restartAt) { prefs.putString("pass",web::wanted); memset(web::wanted,0,sizeof(web::wanted)); restartAt=now+1500; } }
    if (restartAt && int32_t(now-restartAt)>=0) ESP.restart();
    // BOOT held for 5 s: back to the first password, and the scanners are forgotten.
    if (digitalRead(BootButton)) pressedAt=0;
    else if (!pressedAt) pressedAt=now?now:1;
    else if (now-pressedAt>5000) { prefs.clear(); led(16,16,16); delay(1000); ESP.restart(); }
    delay(2);
}
