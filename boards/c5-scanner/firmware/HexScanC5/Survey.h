#pragma once
// The Wi-Fi survey: one channel at a time, 2.4 GHz first, then 5 GHz.
//
// The driver could do all channels in one go, but then nothing else happens
// until it is done, and next to Bluetooth that can take very long. Here the
// Bluetooth link gets its turn between any two channels, a channel that hangs
// is given up after a moment, and Wi-Fi is restarted if it hangs repeatedly.
//
// A served HEXDECK's Bluetooth takes the radio away for moments, and with them
// a channel's beacons can be gone. So channels last longer then, those that
// should not be empty get a second turn at the end, and a network that is
// missed once stays in the list for that one survey.
#include <WiFi.h>
#include <esp_wifi.h>
#include <algorithm>
#include "Air.h"
#include "Capture.h"
#include "Scan.h"

namespace survey {
constexpr uint8_t channels[]={1,2,3,4,5,6,7,8,9,10,11,12,13,36,40,44,48,52,56,60,64,
                              100,104,108,112,116,120,124,128,132,136,140,144,149,153,157,161,165};
constexpr int Channels=sizeof(channels), Two=13, Half=13;     // the first 13 are 2.4 GHz
constexpr uint32_t Listen=150;         // ms per channel, passive
constexpr uint32_t Shared=250;         // the same while Bluetooth serves a HEXDECK: two beacons and a half
constexpr uint32_t Recent=60000;       // a survey older than this says nothing about now
constexpr uint32_t Limit=1200;         // a channel that takes longer hangs
constexpr uint32_t Rest=60;            // after a channel, longer than the link's 50 ms rhythm
constexpr uint32_t Between=3000;       // of surveying between two Bluetooth windows

int from=0, many=Channels;             // this scanner's part of the channels
bool stale=false;                      // the part has changed: start over
int step=0;                            // index into that part, then into again
uint8_t again[Channels];               // channels that get a second turn
int agains=0;
int at() { return step<many?from+step:again[step-many]; }
bool hearing=false;                    // the driver is on a channel
uint32_t hearAt=0, restedAt=0, windowAt=0-Between;       // the first window comes before the first survey
uint32_t stopAt=0;                     // 0: the driver was not asked to stop
int hung=0;                            // channels given up in a row
Net draft[MaxNets];                    // the survey so far
int drafted=0, heard=0;

void begin(uint32_t now) {
    // 2.4 GHz, 5 GHz, or the lower or upper half of 5 GHz
    from=state.share<2?0:state.share<4?Two:Two+Half;
    many=state.share==1?Two:state.share==3?Half:Channels-from; stale=false;
    step=agains=drafted=heard=0;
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
        memcpy(net.bssid,r->bssid,6); net.old=false;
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
bool fresh(uint32_t now) { return state.finishedAt && now-state.finishedAt<Recent; }
// Nothing was heard on this channel. Is that worth a second look?
bool doubtful(uint8_t channel,bool late,uint32_t now) {
    if (late || channel==1 || channel==6 || channel==11) return true;      // most networks are on these
    if (fresh(now)) for (int i=0;i<state.count;++i) if (state.nets[i].channel==channel) return true;
    return false;
}
// Networks of the last survey that this one missed, for one survey only.
void carryOver(uint32_t now) {
    if (!fresh(now)) return;
    for (int i=0;i<state.count && drafted<MaxNets;++i) {
        if (state.nets[i].old) continue;
        int k=0;
        while (k<drafted && memcmp(draft[k].bssid,state.nets[i].bssid,6)) ++k;
        if (k<drafted) continue;
        draft[drafted]=state.nets[i]; draft[drafted++].old=true;
    }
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
// A HEXDECK with several scanners gives each a part. What the last survey knew
// about the other channels says nothing any more.
void share(uint8_t part) {
    if (part==state.share) return;
    state.share=part; state.finishedAt=0; stale=true;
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
        if (step<many && found<=0 && doubtful(channels[from+step],stopAt!=0,now)) again[agains++]=from+step;
        leaveChannel(now);
        return false;
    }
    // Bluetooth's turn.
    if (air::linked() || air::windowAt || now-windowAt>=Between) {
        if (air::hold(now,wired)) return false;
        windowAt=air::linked()?now-Between:now;          // a link that ended may come back at once
        if (air::linked() && now-restedAt<Rest) return false;
    }
    if (!state.scanning || stale) begin(now);
    if (step>=many+agains) {
        state.scanning=false;
        state.lastDuration=now-state.startedAt;
        ++state.seq;
        if (!heard) return true;
        carryOver(now);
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
    state.channel=channels[at()];
    hearAt=now; stopAt=0;
    // A channel that is not allowed here is refused at once.
    if (WiFi.scanNetworks(true,true,true,air::linked()?Shared:Listen,channels[at()])==WIFI_SCAN_RUNNING) hearing=true;
    else { ++state.refused; leaveChannel(now); }
    return false;
}
}
