// Host stand-ins for the hardware calls in Tools.h, plus sample radio data, so
// every 2.0 screen can be drawn on a PC. Shared by screens.cpp and the Lite
// preview. main.cpp's label(), header() and button() come from the includer.
#pragma once
#include <atomic>
enum wifi_auth_mode_t { WIFI_AUTH_OPEN,WIFI_AUTH_WPA2_PSK=3,WIFI_AUTH_WPA3_PSK=6,WIFI_AUTH_OWE=9,WIFI_AUTH_WPA_ENTERPRISE=16 };
constexpr int WIFI_SCAN_RUNNING=-1, WL_CONNECTED=3;
inline uint32_t ntohl(uint32_t v) { return __builtin_bswap32(v); }
struct FakeWifi {
    int scanComplete() { return 0; }
    void scanDelete() {}
    int RSSI(int=0) { return -50; }
    int link=WL_CONNECTED;
    int status() { return link; }
    int scanNetworks(bool,bool,bool,int,int,const char*,const uint8_t*) { return 0; }
    uint32_t gatewayIP() { return ntohl(0xC0A80101); }
    uint32_t localIP() { return ntohl(0xC0A8012A); }
} WiFi;
struct AccessPoint { char name[33], address[18]; int rssi, channel; wifi_auth_mode_t security; bool wps; };
AccessPoint aps[128];
enum class Page { Home, Scanning, List, Detail, TouchTest, Logger, Network, Keyboard, Join, Lan, Ping, Services, Chart, Watch, Settings, Update,
                  Finder, Tracker, Drone, Deauth, Zigbee, Security, Hosts, Gps } page;
constexpr int Rows=5, Capacity=128;
bool bluetooth=false, failed=false;
int first=0, count=0, focus=0, fieldPage=0;
namespace radio { inline bool station() { return true; } }
namespace ble {
struct Device { char address[18],name[32]; int rssi; bool randomAddress,connectable; uint8_t payload[31],length; };
Device devices[8];
bool listening=false;
bool listen(bool (*want)(const live::Advert &)) { live::want=want; return listening=true; }
void unlisten() { listening=false; live::want=nullptr; }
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
void start(State) {}
}
#define HEXDECK_GPS_HINT "Wire a 3.3 V serial GPS to GPIO17 and GPIO18. TX and RX can go either way round. Then take it where it can see the sky."
