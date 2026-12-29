#pragma once
// A made-up Wi-Fi driver for Survey.h: one network per channel, and it can hang.
#include "fake.h"
#include <vector>
uint32_t millis();
struct wifi_ap_record_t { uint8_t bssid[6]; uint8_t ssid[33]; uint8_t primary; int8_t rssi; int authmode; uint32_t wps:1; };
enum { WIFI_SCAN_RUNNING=-1, WIFI_SCAN_FAILED=-2, WIFI_OFF=0, WIFI_STA=1, WIFI_BAND_MODE_AUTO=3 };
namespace fake {
inline bool wifiHangs=false, hearing=false, revives=true;
inline int restarts=0, refuse=0, deaf=0, misses=0;   // deaf: this channel hears nothing, misses times
inline uint32_t until=0;
inline bool empty=false;
inline std::vector<wifi_ap_record_t> aps;
}
struct FakeWiFi {
    int scanNetworks(bool async,bool,bool passive,uint32_t ms,uint8_t channel) {
        assert(async && passive && channel && !fake::hearing);
        scanDelete();
        if (channel==fake::refuse) return WIFI_SCAN_FAILED;
        fake::hearing=true; fake::until=millis()+ms;
        fake::empty=channel==fake::deaf && fake::misses>0;
        if (fake::empty) --fake::misses;
        else for (int i=0;i<2;++i) { wifi_ap_record_t r{}; r.bssid[5]=channel-(channel==2 && i); r.bssid[4]=i; snprintf((char*)r.ssid,33,"net%d",channel); r.primary=channel; r.rssi=-40-i-channel%20; fake::aps.push_back(r); }
        return WIFI_SCAN_RUNNING;
    }
    int scanComplete() {
        if (fake::hearing && (fake::wifiHangs || int32_t(millis()-fake::until)<0)) return WIFI_SCAN_RUNNING;
        fake::hearing=false;
        if (fake::empty) return 0;
        return fake::aps.empty()?WIFI_SCAN_FAILED:int(fake::aps.size());
    }
    void *getScanInfoByIndex(int i) { return &fake::aps[i]; }
    void scanDelete() { fake::aps.clear(); fake::hearing=false; }
    bool mode(int m) { if (m==WIFI_OFF) { ++fake::restarts; if (fake::revives) fake::wifiHangs=false; } return true; }
    void disconnect() {}
    void setBandMode(int) {}
};
inline FakeWiFi WiFi;
inline void esp_wifi_scan_stop() {}
