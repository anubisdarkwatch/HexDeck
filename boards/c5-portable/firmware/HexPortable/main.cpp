// HEXDECK portable C5 (prototype). The C5 opens its own Wi-Fi network and serves
// the HEXDECK app; the browser that opens it is the screen. This side only does
// the radio work: surveys, Bluetooth adverts, and the links to up to three
// ordinary HEXDECK C5 scanners. It never joins or attacks anything.
#include <Arduino.h>
#include <Preferences.h>
#include <esp_heap_caps.h>
// Wi-Fi, Bluetooth and the server need every bit of the internal RAM. The links'
// lines are only passed on, so they get small buffers.
#define HEXDECK_LINK_RING 4096
#define HEXSCREEN_HEAP
#define HEXDECK_LOOK_EVERY 112         // 70 ms, see Radio.h
#include <WiFi.h>
#include "Radio.h"
#include "DualBand.h"
#include "AirLink.h"
#include "Frames.h"
#include "Web.h"
#include "Survey.h"
#include "Version.h"
#include "Board.h"
#if defined(HEXPORTABLE_TDONGLE)
#include "Phone.h"
ScanState state;
void led(uint8_t r,uint8_t g,uint8_t b) {
    static uint32_t was=~0u;
    const uint32_t is=r<<16|g<<8|b;
    if (is==was) return;
    was=is;
    // The LED's supply may be above 3.3 V, so give the levels time to settle.
    auto out=[](uint8_t v) { for (int i=7;i>=0;--i) { digitalWrite(LedData,(v>>i)&1); delayMicroseconds(1); digitalWrite(LedClock,HIGH); delayMicroseconds(1); digitalWrite(LedClock,LOW); } };
    for (int i=0;i<4;++i) out(0);
    out(0xE0|4); out(b); out(g); out(r);
    for (int i=0;i<4;++i) out(0);
}
void ledBegin() { pinMode(LedClock,OUTPUT); pinMode(LedData,OUTPUT); }
#elif defined(HEXPORTABLE_XIAO)
void led(uint8_t r,uint8_t g,uint8_t b) { digitalWrite(27,(r|g|b)?HIGH:LOW); }
void ledBegin() { pinMode(27,OUTPUT); }
#else
void led(uint8_t r,uint8_t g,uint8_t b) { rgbLedWrite(27,r,g,b); }
void ledBegin() {}
#endif
namespace web { extern const char SetupPassword[]="hexdeck-setup"; }
constexpr const char *Keys[]={"airlink","airlink2","airlink3"};
namespace air=dualband::air;
Preferences prefs;
char ssid[24], pass[64];
bool adverts=false;
std::atomic<int> leftWhy{0};           // Wi-Fi's reason for the last phone that left
std::atomic<unsigned> asked{0}, came{0}, refused{0};     // phones: looked for us, joined, failed the password check
unsigned opened=0;                     // times that a page connected
unsigned lowest() { return heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT); }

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
    pinMode(ButtonPin,INPUT_PULLUP);
    ledBegin(); led(8,0,0);
#if defined(HEXPORTABLE_TDONGLE)
    phone::begin();
#endif
    prefs.begin("hexportable",false);
    load();
    if (prefs.getString("pass",pass,sizeof(pass))>1 && frames::password(pass)) web::own=true;
    else strcpy(pass,web::SetupPassword);
    WiFi.persistent(false);
    WiFi.mode(WIFI_AP_STA);
    WiFi.setBandMode(WIFI_BAND_MODE_AUTO);
    uint8_t mac[6]; WiFi.softAPmacAddress(mac);
#if defined(HEXPORTABLE_TDONGLE)
    snprintf(ssid,sizeof(ssid),"HEXDONGLE-%02X%02X",mac[4],mac[5]);     // not to be mistaken for another portable
#else
    snprintf(ssid,sizeof(ssid),"HEXDECK-%02X%02X",mac[4],mac[5]);
#endif
    esp_event_handler_register(WIFI_EVENT,ESP_EVENT_ANY_ID,[](void*,esp_event_base_t,int32_t id,void*) {
        if (id==WIFI_EVENT_AP_PROBEREQRECVED) ++asked;
        if (id==WIFI_EVENT_AP_WRONG_PASSWORD) { ++refused; Serial.println("Phone failed the password check"); }
    },nullptr);
    WiFi.onEvent([](arduino_event_id_t id,arduino_event_info_t info) {
        if (id==ARDUINO_EVENT_WIFI_AP_STACONNECTED) { ++came; Serial.println("Phone joined"); }
        if (id==ARDUINO_EVENT_WIFI_AP_STADISCONNECTED) { leftWhy=info.wifi_ap_stadisconnected.reason; Serial.printf("Phone left, reason %d. Lowest free memory: %u\n",int(leftWhy),lowest()); }
    });
    const bool on=WiFi.softAP(ssid,pass,6,0,4);
#if defined(HEXPORTABLE_TDONGLE)
    // The phone is close by, and full power is a strain on a small board on a USB
    // port. Bluetooth starts when the page is open: until then Wi-Fi has the radio
    // and the memory to itself.
    WiFi.setTxPower(WIFI_POWER_11dBm);
    esp_wifi_set_event_mask(WIFI_EVENT_MASK_NONE);         // tell of phones that look around, for the bottom line
#else
    radio::begin(radio::bt);
#endif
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
#if defined(HEXPORTABLE_TDONGLE)
    case 'd': case 'n': case 'v': phone::heard(f.data(),f.size()); break;
#endif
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
// A new browser. With a screen of our own, ask it what it shows.
void greet() {
    ++opened;
    radio::begin(radio::bt);               // does nothing if it runs already
    Serial.printf("Browser connected. Lowest free memory: %u\n",lowest());
#if defined(HEXPORTABLE_TDONGLE)
    phone::forget();
    frames::Bytes f{'D'}; web::send(f);
#endif
}
#if defined(HEXPORTABLE_TDONGLE)
void show(uint32_t now,uint32_t held,bool saved) {
    static uint32_t askedAt=0; static bool joined=false;
    if (now-askedAt>=500) { askedAt=now; joined=WiFi.softAPgetStationNum()>0; }
    // The bottom line of the codes takes turns: Phones that looked around, Joined,
    // Connected pages or, before the first, those eXcluded by the password; how the chip started (Reset), Why the last one left, least free memory.
    static char why[24]="";
    switch (now/3000%3) {
    case 0: why[0]=0; break;
    case 1: snprintf(why,sizeof(why),"P%u J%u %c%u",asked%1000,came%100,opened?'C':'X',(opened?opened:unsigned(refused))%100); break;
    default: snprintf(why,sizeof(why),"R%d W%d %uk",int(esp_reset_reason()),int(leftWhy),lowest()/1024);
    }
    const bool here=web::client>=0 && joined;       // a phone that left may still count as a client for a while
    if (here && came<2 && opened<2) why[0]=0;       // nothing went wrong
    int links=0;
    for (auto &s:air::slots) links+=s.paired && s.link==air::Link::Up;
    const bool sweeping=survey::running && !survey::one && survey::step<survey::many;
    phone::tick({ssid,pass,web::own,joined,here,saved,links,sweeping?survey::channels[survey::step]:0,held,why},now);
}
#endif
void loop() {
    const uint32_t now=millis();
    static uint32_t statusAt=0, advertAt=0, pressedAt=0, restartAt=0;
    static bool served=false;
    if (web::fresh.exchange(false)) { adverts=air::looking=false; survey::halt(); statusAt=now-1000; served=true; for (auto &s:air::slots) s.tail=s.head.load(); greet(); }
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
        if (s.head==s.tail || !web::room()) continue;
        f.assign({'L',uint8_t(i)});
        for (int c;f.size()<1200 && (c=s.read())>=0;) f.push_back(c);
        web::send(f);
    }
    if (now-advertAt>=100) {
        advertAt=now;
        ble::Heard h;
        f.assign({'B'});
        while (f.size()<1200 && ble::adverts.take(h)) frames::advert(f,h);
        if (f.size()>1 && web::room()) web::send(f);       // or they are lost: more will come
    }
    if (now-statusAt>=1000) {
        statusAt=now;
        f=frames::status(); if (web::room()) web::send(f);
        if (!web::own) led((now/1000)&1?16:0,0,0);      // red, blinking: waits for a password
        else if (web::client>=0) led(10,6,0);           // gold: a browser is here
        else led(4,0,0);
    }
    // A password was chosen: store it and start again with it.
    { std::lock_guard<std::mutex> lock(web::guard);
      if (web::wanted[0] && !restartAt) { prefs.putString("pass",web::wanted); memset(web::wanted,0,sizeof(web::wanted)); restartAt=now+1500; } }
    if (restartAt && int32_t(now-restartAt)>=0) ESP.restart();
    // BOOT held for 5 s: back to the first password, and the scanners are forgotten.
    if (digitalRead(ButtonPin)) {
#if defined(HEXPORTABLE_TDONGLE)
        if (pressedAt && now-pressedAt>30 && now-pressedAt<900) phone::press(now);
#endif
        pressedAt=0;
    }
    else if (!pressedAt) pressedAt=now?now:1;
    else if (now-pressedAt>5000) { prefs.clear(); led(16,16,16); delay(1000); ESP.restart(); }
#if defined(HEXPORTABLE_TDONGLE)
    show(now,pressedAt?now-pressedAt:0,restartAt!=0);
#endif
    delay(2);
}
