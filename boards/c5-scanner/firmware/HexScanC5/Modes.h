#pragma once
// Listening modes a HEXDECK 2.0 can ask for between surveys. All of them only
// receive. Wi-Fi modes use the radio's monitor mode; ZIGBEE turns Wi-Fi off and
// uses the C5's 802.15.4 radio on channels 11-26.
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_ieee802154.h>
#include "Scan.h"
#include "Live.h"
#include "LongRange.h"

// ---- 802.15.4 interrupt side ----
// Callbacks run in interrupt context, so they only copy the start of each frame.
namespace mesh154 {
struct Heard { uint8_t size, bytes[24]; int8_t rssi; };
constexpr unsigned Slots=16;
DRAM_ATTR volatile Heard ring[Slots];
DRAM_ATTR volatile unsigned head=0, tail=0;
DRAM_ATTR volatile uint32_t frames=0;
DRAM_ATTR volatile int8_t level=-100;
DRAM_ATTR volatile bool measured=false;
}
extern "C" void IRAM_ATTR esp_ieee802154_receive_done(uint8_t *frame,esp_ieee802154_frame_info_t *info) {
    using namespace mesh154;
    frames=frames+1;
    if (head-tail<Slots) {
        volatile Heard &h=ring[head%Slots];
        int n=frame[0]>2?frame[0]-2:0;           // frame[0] counts the two checksum bytes
        if (n>24) n=24;
        for (int i=0;i<n;++i) h.bytes[i]=frame[1+i];
        h.size=n; h.rssi=info->rssi;
        head=head+1;
    }
    esp_ieee802154_receive_handle_done(frame);
}
extern "C" void IRAM_ATTR esp_ieee802154_energy_detect_done(int8_t power) { mesh154::level=power; mesh154::measured=true; }

namespace modes {
constexpr uint32_t Patience=10000;     // back to scanning when the host stops asking
constexpr uint8_t two[]={1,6,11,2,7,12,3,8,13,4,9,5,10};
constexpr uint8_t five[]={36,40,44,48,149,153,157,161,165,52,56,60,64,100,104,108,112,116,120,124,128,132,136,140,144};
constexpr uint8_t drones[]={6,149,6,1,6,44,6,11};   // Remote ID beacons favour 6; NAN uses 6, 44 and 149
constexpr uint8_t cameras[]={11,6,1,149,11,6,1,36};     // they search mostly on 2.4 GHz
uint8_t both[sizeof(two)+sizeof(five)];

Mode wanted=Mode::Scan;
uint32_t wantedAt=0;
uint8_t target[6]{}, targetChannel=0;
Print *host=nullptr;                   // the port that asked
uint32_t statAt=0, seenFrames=0, seenKicks=0;
uint32_t kickWindow=0; int kickLines=0;
volatile int trackBest=-128;
uint8_t channel154=11;
uint32_t hopAt=0;
uint32_t forgotAt=0;
uint32_t turnAt=0;                    // DronesFar: when the radio last changed jobs

void IRAM_ATTR onTrack(void *data,wifi_promiscuous_pkt_type_t) {
    auto *p=static_cast<wifi_promiscuous_pkt_t*>(data);
    if (p->rx_ctrl.sig_len<24 || memcmp(p->payload+10,target,6)) return;   // sent by the target
    if (p->rx_ctrl.rssi>trackBest) trackBest=p->rx_ctrl.rssi;
}

// "HXS1 MODE <words>" from a host.
void request(char *words,Print &port,uint32_t now) {
    char *name=strtok(words," "), *mac=strtok(nullptr," "), *ch=strtok(nullptr," ");
    if (!name) return;
    Mode m=Mode::Scan;
    if (!strcmp(name,"SNIFF")) m=Mode::Sniff;
    else if (!strcmp(name,"SNIFF5")) m=Mode::Sniff5;
    else if (!strcmp(name,"NAMES")) m=Mode::Names;
    else if (!strcmp(name,"NAMES5")) m=Mode::Names5;
    else if (!strcmp(name,"RID")) m=Mode::Drones;
    else if (!strcmp(name,"RIDL")) m=Mode::DronesFar;
    else if (!strcmp(name,"CAMS")) m=Mode::Cameras;
    else if (!strcmp(name,"ZIGBEE")) m=Mode::Zigbee;
    else if (!strcmp(name,"TRACK")) {
        unsigned b[6];
        int c=ch?atoi(ch):0;
        if (!mac || c<1 || c>177 || sscanf(mac,"%2x:%2x:%2x:%2x:%2x:%2x",b,b+1,b+2,b+3,b+4,b+5)!=6) return;
        bool moved=c!=targetChannel;
        for (int i=0;i<6;++i) { moved|=target[i]!=b[i]; target[i]=b[i]; }
        targetChannel=c;
        if (moved && state.mode==Mode::Track) esp_wifi_set_channel(c,WIFI_SECOND_CHAN_NONE);
        m=Mode::Track;
    }
    wanted=m; wantedAt=now; host=&port;
}

void enter(Mode m,uint32_t now) {
    state.mode=m; state.modeAt=now;
    state.heard=state.alerts=0; state.trackRssi=-128;
    state.meshCount=0;
    for (auto &l:state.level) l=-100;
    live::frames=live::kicks=0; live::rids.clear(); live::blows.clear(); live::calls.clear(); live::spots.clear();
    live::forgetNames(); forgotAt=now;
    live::wantNames=m==Mode::Names || m==Mode::Names5;
    live::wantCameras=m==Mode::Cameras;
    seenFrames=seenKicks=0; statAt=now; trackBest=-128;
    switch (m) {
    case Mode::Sniff: case Mode::Names:
        memcpy(both,two,sizeof(two)); memcpy(both+sizeof(two),five,sizeof(five));
        sniff::start(both,sizeof(both),200);
        break;
    case Mode::Sniff5: case Mode::Names5: sniff::start(five,sizeof(five),200); break;
    case Mode::Drones: case Mode::DronesFar: turnAt=now; sniff::start(drones,sizeof(drones),500); break;
    case Mode::Cameras: sniff::start(cameras,sizeof(cameras),300); break;
    case Mode::Track: {
        wifi_promiscuous_filter_t filter{WIFI_PROMIS_FILTER_MASK_MGMT|WIFI_PROMIS_FILTER_MASK_DATA};
        esp_wifi_set_promiscuous_filter(&filter);
        esp_wifi_set_promiscuous_rx_cb(onTrack);
        esp_wifi_set_promiscuous(true);
        esp_wifi_set_channel(targetChannel,WIFI_SECOND_CHAN_NONE);
        break; }
    case Mode::Zigbee:
        esp_wifi_stop();
        esp_ieee802154_enable();
        esp_ieee802154_set_promiscuous(true);
        esp_ieee802154_set_rx_when_idle(true);
        mesh154::head=mesh154::tail=0; mesh154::frames=0; mesh154::measured=false;
        channel154=26; hopAt=0;
        break;
    default: break;
    }
}
void leave() {
    if (state.mode==Mode::Zigbee) { esp_ieee802154_sleep(); esp_ieee802154_disable(); esp_wifi_start(); delay(50); }
    else if (state.mode==Mode::Track) esp_wifi_set_promiscuous(false);
    else { sniff::stop(); longrange::stop(); }
    live::wantNames=live::wantCameras=false;
    state.mode=Mode::Scan;
}

void put(const char *fmt,...) __attribute__((format(printf,1,2)));
void put(const char *fmt,...) {
    if (!host) return;
    char line[120];
    va_list args; va_start(args,fmt); vsnprintf(line,sizeof(line),fmt,args); va_end(args);
    host->print(line);
}

void stat(uint32_t now) {
    uint32_t f=live::frames, k=live::kicks;
    put("HXS1 STAT %u %lu %lu\n",unsigned(live::channel),(unsigned long)(f-seenFrames),(unsigned long)(k-seenKicks));
    state.heard+=f-seenFrames; state.alerts+=k-seenKicks;
    if (k!=seenKicks) state.alertAt=now;
    seenFrames=f; seenKicks=k; statAt=now;
}
bool forDrones() { return state.mode==Mode::Drones || state.mode==Mode::DronesFar; }
// Four seconds of Wi-Fi, one pass of the drone channels, then three of
// long-range Bluetooth. Without that radio mode it stays on Wi-Fi.
void takeTurns(uint32_t now) {
    if (state.mode!=Mode::DronesFar || longrange::failed) return;
    if (now-turnAt<(longrange::listening?3000u:4000u)) return;
    turnAt=now;
    if (longrange::listening) longrange::pause();
    else { sniff::stop(); if (longrange::start(true)) return; }
    sniff::start(drones,sizeof(drones),500);
}
void wifiTick(uint32_t now) {
    if (now-statAt>=200) stat(now);              // before the hop, so it names the channel it counted on
    sniff::tick(now);
    takeTurns(now);
    state.channel=live::channel;
    if (now-kickWindow>=1000) { kickWindow=now; kickLines=0; }
    live::Blow b;
    while (live::blows.take(b)) {
        if (forDrones() || ++kickLines>20) continue;
        const uint8_t *f=b.kick.from,*s=b.kick.bssid,*t=b.kick.to;
        put("HXS1 DEAUTH %u %d %c %02x:%02x:%02x:%02x:%02x:%02x %02x:%02x:%02x:%02x:%02x:%02x %02x:%02x:%02x:%02x:%02x:%02x %u\n",
            b.channel,b.rssi,b.kick.disassoc?'A':'D',f[0],f[1],f[2],f[3],f[4],f[5],s[0],s[1],s[2],s[3],s[4],s[5],
            t[0],t[1],t[2],t[3],t[4],t[5],b.kick.reason);
    }
    if (now-forgotAt>=4000) { forgotAt=now; live::forgetNames(); }   // names are repeated this often
    live::Called c;
    while (live::calls.take(c)) {
        if (++kickLines>40) continue;
        char hex[67];
        for (int i=0;i<int(strlen(c.name));++i) sprintf(hex+2*i,"%02x",uint8_t(c.name[i]));
        put("HXS1 NAME %u %d %02x:%02x:%02x:%02x:%02x:%02x %s\n",c.channel,c.rssi,c.mac[0],c.mac[1],c.mac[2],c.mac[3],c.mac[4],c.mac[5],hex);
    }
    live::Spotted s;
    while (live::spots.take(s)) {
        if (++kickLines>40) continue;
        put("HXS1 CAM %d %u %d %02x:%02x:%02x:%02x:%02x:%02x\n",int(s.sign),s.channel,s.rssi,s.mac[0],s.mac[1],s.mac[2],s.mac[3],s.mac[4],s.mac[5]);
        ++state.alerts;
        if (arsenal::signs[int(s.sign)].likely) state.alertAt=now;
    }
    live::Rid r;
    while (live::rids.take(r)) {
        char hex[2*sizeof(r.message)+1];
        for (unsigned i=0;i<sizeof(r.message);++i) sprintf(hex+2*i,"%02x",r.message[i]);
        put("HXS1 RID %02x:%02x:%02x:%02x:%02x:%02x %d %s%s\n",r.mac[0],r.mac[1],r.mac[2],r.mac[3],r.mac[4],r.mac[5],r.rssi,hex,r.link==live::LongRange?" L":"");
        if (forDrones()) { ++state.alerts; state.alertAt=now; }
    }
}
void trackTick(uint32_t now) {
    state.channel=targetChannel;
    if (now-statAt<250) return;
    statAt=now;
    int best=trackBest; trackBest=-128;
    if (best<=-128) return;
    state.trackRssi=best; state.alertAt=now;
    put("HXS1 TRK %d\n",best);
}
void zigbeeTick(uint32_t now) {
    using namespace mesh154;
    static bool listening=false;
    if (measured && !listening) { listening=true; esp_ieee802154_receive(); }
    while (tail!=head) {
        uint8_t bytes[24];
        volatile Heard &h=ring[tail%Slots];
        int n=h.size, rssi=h.rssi;
        for (int i=0;i<n;++i) bytes[i]=h.bytes[i];
        tail=tail+1;
        arsenal::Mesh m;
        if (!arsenal::mesh(bytes,n,m)) continue;
        put("HXS1 ZN %04x %u %04x %d %c\n",m.pan,channel154,m.source,rssi,m.thread?'T':'Z');
        int k=0;
        while (k<state.meshCount && state.mesh[k]!=m.pan) ++k;
        if (k==state.meshCount && k<int(sizeof(state.mesh)/sizeof(*state.mesh))) { state.mesh[state.meshCount++]=m.pan; state.alertAt=now; }
    }
    if (hopAt && now-hopAt<220) return;
    if (hopAt) {
        uint32_t f=frames; frames=0;
        state.level[channel154-11]=level; state.heard+=f;
        put("HXS1 ZB %u %lu %d\n",channel154,(unsigned long)f,int(level));
    }
    hopAt=now;
    channel154=channel154>=26?11:channel154+1;
    state.channel=channel154;
    esp_ieee802154_set_channel(channel154);
    measured=listening=false;
    esp_ieee802154_energy_detect(500);           // 8 ms, then listen for frames
}
void tick(uint32_t now) {
    if (state.mode==Mode::Zigbee) zigbeeTick(now);
    else if (state.mode==Mode::Track) trackTick(now);
    else wifiTick(now);
}
}
