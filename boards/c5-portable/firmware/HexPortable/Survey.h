#pragma once
// The C5's own Wi-Fi survey, one channel at a time. Between two channels the
// radio goes back to the browser's network, which is why the page stays alive.
#include <WiFi.h>
#include <esp_wifi.h>
#include "Web.h"
namespace survey {
constexpr uint8_t channels[]={1,2,3,4,5,6,7,8,9,10,11,12,13,36,40,44,48,52,56,60,64,
                              100,104,108,112,116,120,124,128,132,136,140,144,149,153,157,161,165};
constexpr uint32_t Home=70, Limit=1200;        // ms on the own network between two channels; a channel that hangs
inline bool running=false, hearing=false, only=false;
inline uint8_t one=0, mac[6]{};
inline int step=0, many=0, heard=0;
inline uint32_t ms=120, at=0, stopAt=0;
inline void halt() {
    if (hearing) { esp_wifi_scan_stop(); for (int i=0;i<30 && WiFi.scanComplete()==WIFI_SCAN_RUNNING;++i) delay(10); WiFi.scanDelete(); }
    running=hearing=false;
}
inline void begin(const frames::Bytes &f) {    // a w frame
    if (f.size()!=11) return;
    halt();
    one=f[1]; ms=constrain(f[2]|f[3]<<8,60,400); only=f[4]; memcpy(mac,&f[5],6);
    many=one?1:int(sizeof(channels)); step=heard=0; at=millis()-Home; running=true;
}
inline void tick(uint32_t now) {
    if (!running) return;
    if (hearing) {
        const int found=WiFi.scanComplete();
        if (found==WIFI_SCAN_RUNNING) {
            if (now-at<Limit) return;
            if (!stopAt) { stopAt=now?now:1; esp_wifi_scan_stop(); }
            if (now-stopAt<300) return;
        }
        if (found>=0) ++heard;
        frames::Bytes f{'w',0};
        for (int i=0;i<found;++i) if (auto *r=static_cast<wifi_ap_record_t*>(WiFi.getScanInfoByIndex(i)))
            frames::network(f,r->bssid,r->primary,r->rssi,r->authmode,r->wps,reinterpret_cast<const char*>(r->ssid));
        WiFi.scanDelete();
        hearing=false; at=now; ++step;
        if (step>=many) { f[0]='W'; f[1]=!heard; running=false; }
        if (f.size()>2 || !running) web::send(f);
        return;
    }
    if (now-at<Home) return;
    const uint8_t channel=one?one:channels[step];
    at=now; stopAt=0;
    if (WiFi.scanNetworks(true,true,true,ms,channel,nullptr,only?mac:nullptr)==WIFI_SCAN_RUNNING) { hearing=true; return; }
    if (++step>=many) { frames::Bytes f{'W',uint8_t(!heard)}; running=false; web::send(f); }     // not allowed here
}
}
