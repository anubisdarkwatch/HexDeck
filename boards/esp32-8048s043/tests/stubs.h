// Host stand-ins for the hardware calls in Tools.h, plus sample radio data, so
// every 2.0 screen can be drawn on a PC. Shared by screens.cpp and the Lite
// preview. main.cpp's label(), header() and button() come from the includer.
#pragma once
#include <atomic>
#include <cstdarg>
#include <map>
#include <string>
#include <vector>
enum wifi_auth_mode_t { WIFI_AUTH_OPEN,WIFI_AUTH_WPA2_PSK=3,WIFI_AUTH_WPA3_PSK=6,WIFI_AUTH_OWE=9,WIFI_AUTH_WPA_ENTERPRISE=16 };
constexpr int WIFI_SCAN_RUNNING=-1, WL_CONNECTED=3;
inline uint32_t ntohl(uint32_t v) { return __builtin_bswap32(v); }
struct FakeWifi {
    int finds=0;
    int scanComplete() { return finds; }
    void scanDelete() {}
    int RSSI(int=0) { return -50; }
    const uint8_t *BSSID(int=0) { static const uint8_t none[6]{}; return none; }
    struct Name { const char *s; const char *c_str() const { return s; } };
    Name SSID() { return {"HomeNet"}; }
    int link=WL_CONNECTED;
    int status() { return link; }
    int scanNetworks(bool,bool,bool,int,int=0,const char* =nullptr,const uint8_t* =nullptr) { return -1; }
    uint32_t gatewayIP() { return ntohl(0xC0A80101); }
    uint32_t localIP() { return ntohl(0xC0A8012A); }
} WiFi;
struct AccessPoint { char name[33], address[18]; int rssi, channel; wifi_auth_mode_t security; bool wps; };
AccessPoint aps[128];
enum class Page { Home, Scanning, List, Detail, TouchTest, Logger, Network, Keyboard, Join, Lan, Ping, Services, Chart, Watch, Settings, Update,
                  Finder, Tracker, Drone, Deauth, Zigbee, Security, Hosts, Gps, Guard, Fake, Cams, Pair, Spectrum, Fpv, Crowd, Gadgets, Room, Web } page;
constexpr int Capacity=128;
#ifndef HEXDECK_INK
constexpr int Rows=5;
#endif
// What the next Home Guard scan finds.
std::vector<AccessPoint> air;
void readAp(int i,bool,AccessPoint &ap) { ap=air[i]; }
// Saved settings.
struct {
    std::map<std::string,std::string> kept;
    size_t putBytes(const char *k,const void *p,size_t n) { kept[k].assign(static_cast<const char*>(p),n); return n; }
    size_t getBytes(const char *k,void *p,size_t n) { auto &v=kept[k]; if (v.size()>n) return 0; memcpy(p,v.data(),v.size()); return v.size(); }
    void remove(const char *k) { kept.erase(k); }
    size_t putBool(const char *k,bool v) { kept[k]=v?"1":"0"; return 1; }
    bool getBool(const char *k,bool other) { auto i=kept.find(k); return i==kept.end()?other:i->second=="1"; }
} prefs;
bool prefsReady=true;
bool bluetooth=false, failed=false;
int first=0, count=0, total=0, focus=0, fieldPage=0;
inline void esp_wifi_scan_stop() {}
constexpr char BoardName[]="test";
namespace radio {
enum class State { Cold, Starting, Ready, Failed };
struct Stack { State status=State::Cold; } wifi;
void begin(Stack &s) { if (s.status==State::Cold) s.status=State::Ready; }
inline bool station() { return true; }
}
namespace net {
std::string note;
int slips=0, leaves=0;
void disconnect() { WiFi.link=0; ++leaves; } void menu() {}
void slipIn(const char *,const char *) { ++slips; }
void connectProfile(const char *,const char *,bool=false) {}
bool login(char *ssid,char *pass) { strcpy(ssid,"HomeNet"); strcpy(pass,"open sesame"); return WiFi.link==WL_CONNECTED; }
}
namespace ble {
struct Device { char address[18],name[32]; int rssi; bool randomAddress,connectable; uint8_t payload[31],length; };
Device devices[8];
bool listening=false;
bool listen(bool (*want)(const live::Advert &)) { live::want=want; return listening=true; }
void unlisten() { listening=false; live::want=nullptr; }
void release() { unlisten(); }
}
void home() {}
void scan() {}
void details() {}
void delay(int) {}
namespace logger { void open() {} }
void settingsScreen() {}
struct { void restart() {} } ESP;
#define HEXDECK_OTA "s3"
namespace ota {
std::atomic<State> state{State::Idle};
std::atomic<int> percent{0};
std::atomic<const char*> problem{""};
Release release{};
void start(State what) { state=what; }
Last lastTry;
Last &last() { return lastTry; }
Stage stageNow=Stage::None;
void step(Stage s,int=0) { stageNow=s; }
}
#define HEXDECK_GPS_HINT "Wire a 3.3 V serial GPS to GPIO17 and GPIO18. TX and RX can go either way round. Then take it where it can see the sky."
#include "LongRange.h"
#include "Makers.h"
#include "Ward.h"
#include "Demo.h"
const char *maker(const char *address,bool ap=true) {
    uint8_t mac[6];
    if (!dualband::parseMac(address,mac)) return nullptr;
    return ap?makers::ofRadio(mac):makers::find(mac);
}
const char *security(wifi_auth_mode_t s) { return s==0?"Open":s==6?"WPA3":s==7?"WPA2/WPA3":"WPA2"; }
