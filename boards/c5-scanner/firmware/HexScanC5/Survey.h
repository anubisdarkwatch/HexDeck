#pragma once
// The Wi-Fi survey: one channel at a time, 2.4 GHz first, then 5 GHz.
//
// The driver could do all channels in one go, but then nothing else happens
// until it is done, and next to Bluetooth that can take very long. Here the
// Bluetooth link gets its turn between any two channels, a channel that hangs
// is given up after a moment, and Wi-Fi is restarted if it hangs repeatedly.
#include <WiFi.h>
#include <esp_wifi.h>
#include <algorithm>
#include "Air.h"
#include "Capture.h"
#include "Scan.h"

namespace survey {
constexpr uint8_t channels[]={1,2,3,4,5,6,7,8,9,10,11,12,13,36,40,44,48,52,56,60,64,
                              100,104,108,112,116,120,124,128,132,136,140,144,149,153,157,161,165};
constexpr int Channels=sizeof(channels);
constexpr uint32_t Listen=150;         // ms per channel, passive
constexpr uint32_t Limit=1200;         // a channel that takes longer hangs
constexpr uint32_t Rest=60;            // after a channel, longer than the link's 50 ms rhythm
constexpr uint32_t Between=3000;       // of surveying between two Bluetooth windows

int step=0;                            // index into channels
bool hearing=false;                    // the driver is on a channel
uint32_t hearAt=0, restedAt=0, windowAt=0-Between;       // the first window comes before the first survey
uint32_t stopAt=0;                     // 0: the driver was not asked to stop
int hung=0;                            // channels given up in a row
Net draft[MaxNets];                    // the survey so far
int drafted=0, heard=0;

void begin(uint32_t now) {
    step=drafted=heard=0;
    state.scanning=true;
    state.startedAt=now;
}
// Adds the driver's results: each network once, the strongest if there are
// more than fit.
void gather(int found) {
    for (int i=0;i<found;++i) {
        auto *r=static_cast<wifi_ap_record_t*>(WiFi.getScanInfoByIndex(i));
        if (!r) continue;
        int k=0;
        while (k<drafted && memcmp(draft[k].bssid,r->bssid,6)) ++k;
        if (k<drafted) { if (r->rssi<=draft[k].rssi) continue; }
        else if (drafted<MaxNets) ++drafted;
        else {
            for (int w=k=0;w<MaxNets;++w) if (draft[w].rssi<draft[k].rssi) k=w;
            if (r->rssi<=draft[k].rssi) continue;
        }
        Net &net=draft[k];
        memcpy(net.bssid,r->bssid,6);
        net.channel=r->primary; net.rssi=r->rssi; net.auth=r->authmode; net.wps=r->wps;
        snprintf(net.ssid,sizeof(net.ssid),"%s",reinterpret_cast<const char*>(r->ssid));
    }
}
void radioOn() {
    capture::Fence fence;
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    WiFi.setBandMode(WIFI_BAND_MODE_AUTO);
}
void leaveChannel(uint32_t now) {
    WiFi.scanDelete();
    hearing=false; stopAt=0; restedAt=now;
    ++step;
}
// Stops early, for a mode. True once the driver has let go.
bool halt(uint32_t now) {
    if (hearing) {
        if (!stopAt) { stopAt=now?now:1; esp_wifi_scan_stop(); }
        if (WiFi.scanComplete()==WIFI_SCAN_RUNNING && now-stopAt<1000) return false;
        leaveChannel(now);
    }
    state.scanning=false;
    return true;
}
// Call from loop(). wired: a HEXDECK on a wire is being served. True when a
// survey has just ended; heard is 0 if no channel could be heard.
bool tick(uint32_t now,bool wired) {
    if (hearing) {
        int found=WiFi.scanComplete();
        if (found==WIFI_SCAN_RUNNING) {
            if (now-hearAt<Limit) return false;
            if (!stopAt) { stopAt=now?now:1; ++state.late; esp_wifi_scan_stop(); }
            if (now-stopAt<300) return false;
            if (++hung>=3) { hung=0; ++state.restarts; WiFi.mode(WIFI_OFF); radioOn(); }
        } else {
            if (found>=0) { ++heard; gather(found); }
            if (!stopAt) hung=0;
        }
        leaveChannel(now);
        return false;
    }
    // Bluetooth's turn.
    if (air::linked() || air::windowAt || now-windowAt>=Between) {
        if (air::hold(now,wired)) return false;
        windowAt=air::linked()?now-Between:now;          // a link that ended may come back at once
        if (air::linked() && now-restedAt<Rest) return false;
    }
    if (!state.scanning) begin(now);
    if (step>=Channels) {
        state.scanning=false;
        state.lastDuration=now-state.startedAt;
        ++state.seq;
        if (!heard) return true;
        std::sort(draft,draft+drafted,[](const Net &a,const Net &b){ return a.rssi>b.rssi; });
        state.band24=state.band5=0;
        for (int i=0;i<drafted;++i) {
            state.nets[i]=draft[i];
            ++(draft[i].channel>14 ? state.band5 : state.band24);
        }
        state.count=drafted;
        state.finishedAt=now;
        return true;
    }
    state.channel=channels[step];
    hearAt=now; stopAt=0;
    // A channel that is not allowed here is refused at once.
    if (WiFi.scanNetworks(true,true,true,Listen,channels[step])==WIFI_SCAN_RUNNING) hearing=true;
    else { ++state.refused; leaveChannel(now); }
    return false;
}
}
