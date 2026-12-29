#pragma once
// Listening modes a HEXDECK 2.0 can ask for between surveys. All of them only
// receive. Wi-Fi modes use the radio's monitor mode; ZIGBEE turns Wi-Fi off and
// uses the C5's 802.15.4 radio on channels 11-26.
#include <WiFi.h>
#include <esp_wifi.h>
#include "Scan.h"
#include "Live.h"
#include "LongRange.h"
#include "Mesh154.h"
#include "Waves.h"
#include "Capture.h"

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
bool onAir=false;                      // which is the Bluetooth link
uint32_t breathAt=0;                   // when Wi-Fi last made way for it
bool breathing=false;
uint32_t statAt=0, seenFrames=0, seenKicks=0;
uint32_t kickWindow=0; int kickLines=0;
volatile int trackBest=-128;
uint32_t forgotAt=0;
waves::Sweep sweep;                    // Waves
int way=-1;                            // of setting the gain, once it was tried out
int stop=0, fault=0;
uint32_t turnAt=0;                    // DronesFar: when the radio last changed jobs

void IRAM_ATTR onTrack(void *data,wifi_promiscuous_pkt_type_t) {
    auto *p=static_cast<wifi_promiscuous_pkt_t*>(data);
    if (p->rx_ctrl.sig_len<24 || memcmp(p->payload+10,target,6)) return;   // sent by the target
    if (p->rx_ctrl.rssi>trackBest) trackBest=p->rx_ctrl.rssi;
}

// "HXS1 MODE <words>" from a host.
// Long-range Bluetooth would cut a wireless link, so there RIDL means RID.
void request(char *words,Print &port,uint32_t now,bool wireless=false) {
    char *name=strtok(words," "), *mac=strtok(nullptr," "), *ch=strtok(nullptr," ");
    if (!name) return;
    Mode m=Mode::Scan;
    if (!strcmp(name,"SNIFF")) m=Mode::Sniff;
    else if (!strcmp(name,"SNIFF5")) m=Mode::Sniff5;
    else if (!strcmp(name,"NAMES")) m=Mode::Names;
    else if (!strcmp(name,"NAMES5")) m=Mode::Names5;
    else if (!strcmp(name,"RID")) m=Mode::Drones;
    else if (!strcmp(name,"RIDL")) m=wireless?Mode::Drones:Mode::DronesFar;
    else if (!strcmp(name,"CAMS")) m=Mode::Cameras;
    else if (!strcmp(name,"ZIGBEE")) m=Mode::Zigbee;
    else if (!strcmp(name,"WAVE")) m=Mode::Waves;
    else if (!strcmp(name,"WAVE5")) m=Mode::Waves5;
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
    wanted=m; wantedAt=now; host=&port; onAir=wireless;
}

void enter(Mode m,uint32_t now) {
    state.mode=m; state.modeAt=now;
    breathing=false; breathAt=now;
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
    case Mode::DronesFar: air::stop();             // long range runs the controller itself
        [[fallthrough]];
    case Mode::Drones: turnAt=now; sniff::start(drones,sizeof(drones),500); break;
    case Mode::Cameras: sniff::start(cameras,sizeof(cameras),300); break;
    case Mode::Track: {
        wifi_promiscuous_filter_t filter{WIFI_PROMIS_FILTER_MASK_MGMT|WIFI_PROMIS_FILTER_MASK_DATA};
        esp_wifi_set_promiscuous_filter(&filter);
        esp_wifi_set_promiscuous_rx_cb(onTrack);
        esp_wifi_set_promiscuous(true);
        esp_wifi_set_channel(targetChannel,WIFI_SECOND_CHAN_NONE);
        break; }
    case Mode::Waves: case Mode::Waves5: {
        // Monitor mode keeps the receiver on. What it receives is not looked at.
        wifi_promiscuous_filter_t filter{WIFI_PROMIS_FILTER_MASK_MGMT};
        esp_wifi_set_promiscuous_filter(&filter);
        esp_wifi_set_promiscuous_rx_cb(nullptr);
        esp_wifi_set_promiscuous(true);
        fault=capture::begin();
        sweep.most=capture::mostGain();
        sweep.open(m==Mode::Waves5); stop=0; way=-1;
        live::channel=waves::channel(sweep.five,0);
        break; }
    case Mode::Zigbee:
        esp_wifi_stop();
        mesh154::begin();
        break;
    default: break;
    }
}
void leave() {
    if (state.mode==Mode::Zigbee) { mesh154::end(); esp_wifi_start(); delay(50); }
    else if (state.mode==Mode::Track) esp_wifi_set_promiscuous(false);
    else if (state.mode==Mode::Waves || state.mode==Mode::Waves5) { esp_wifi_set_promiscuous(false); capture::end(); }
    else {
        sniff::stop(); longrange::stop();
        if (state.mode==Mode::DronesFar) air::start();
    }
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
    mesh154::tick(now,[&](const arsenal::Mesh &m,int channel,int rssi) {
        put("HXS1 ZN %04x %d %04x %d %c\n",m.pan,channel,m.source,rssi,m.thread?'T':'Z');
        int k=0;
        while (k<state.meshCount && state.mesh[k]!=m.pan) ++k;
        if (k==state.meshCount && k<int(sizeof(state.mesh)/sizeof(*state.mesh))) { state.mesh[state.meshCount++]=m.pan; state.alertAt=now; }
    },[&](int channel,uint32_t frames,int level) {
        state.level[channel-11]=level; state.heard+=frames;
        put("HXS1 ZB %d %lu %d\n",channel,(unsigned long)frames,level);
    });
    state.channel=mesh154::channel;
}
// On the first channel, which any country allows. Takes about a tenth of a second.
void tryGains() {
    static waves::Trial trial;
    trial=waves::Trial();
    esp_wifi_set_channel(waves::channel(sweep.five,0),WIFI_SECOND_CHAN_NONE);
    delay(5);
    for (int w=0;w<waves::Trial::Ways;++w) for (int k=0;k<waves::Trial::Steps;++k) {
        for (int i=0;i<waves::Trial::Looks;++i) {
            if (!capture::take(std::min<int>(waves::Trial::gains[k],sweep.most),w)) trial.add(capture::samples);
            delayMicroseconds(300);
        }
        trial.step(w,k);
    }
    way=trial.best(); sweep.steer=way!=capture::Automatic;
    memcpy(state.trial,trial.db,sizeof(state.trial)); state.way=way;
    for (int w=0;w<waves::Trial::Ways;++w) put("HXS1 WVTRY %d %d %d %d %d\n",w,trial.db[w][0],trial.db[w][1],trial.db[w][2],trial.db[w][3]);
}
// A few stops of the sweep at a time, so that the link and the screen get their turn.
void wavesTick(uint32_t now) {
    if (fault) { if (now-statAt>=1000) { statAt=now; put("HXS1 WVERR %d\n",fault); } return; }
    if (way<0) { tryGains(); return; }
    const bool five=sweep.five;
    const uint32_t began=millis();
    while (millis()-began<35) {
        const int ch=waves::channel(five,stop);
        if (esp_wifi_set_channel(ch,WIFI_SECOND_CHAN_NONE)==ESP_OK) {      // refused where a channel is not allowed
            live::channel=ch; state.channel=ch;
            delay(3);
            // Snapshots with a jump of the receiver are made up for, within reason.
            const int want=4*waves::shots(five);
            for (int i=0,good=0;good<want && i<2*waves::shots(five);++i) {
                const int e=capture::take(sweep.gain,way);
                if (e) state.trackRssi=e; else good+=sweep.add(stop,capture::samples);
                delayMicroseconds(400);
            }
        } else state.trackRssi=9;
        if (++stop<waves::stops(five)) continue;
        stop=0;
        if (!sweep.taken) { put("HXS1 WVERR %d\n",state.trackRssi); sweep.begin(); return; }
        const int gain=sweep.gain;
        sweep.finish();
        char text[waves::Columns+1];
        sweep.write(text);
        put("HXS1 WV %c %d %s\n",five?'5':'2',gain,text);
        state.waveGain=gain; state.waveLow=sweep.shownLow; state.waveHigh=sweep.shownHigh; state.waveSpread=sweep.shownSpread;
        memcpy(state.wave,sweep.level,sizeof(state.wave)); ++state.waves;
        return;
    }
}
// Listening keeps the radio busy without a break, so a Bluetooth link gets
// 120 ms of every second to itself.
bool breathe(uint32_t now) {
    if (!onAir || state.mode==Mode::Zigbee) return false;
    if (breathing) {
        if (now-breathAt<120) return true;
        breathing=false; breathAt=now;
        esp_wifi_set_promiscuous(true);
        esp_wifi_set_channel(state.mode==Mode::Track?targetChannel:uint8_t(live::channel),WIFI_SECOND_CHAN_NONE);
    } else if (now-breathAt>=880) {
        breathing=true; breathAt=now;
        esp_wifi_set_promiscuous(false);
        return true;
    }
    return false;
}
void tick(uint32_t now) {
    if (breathe(now)) return;
    if (state.mode==Mode::Zigbee) zigbeeTick(now);
    else if (state.mode==Mode::Track) trackTick(now);
    else if (state.mode==Mode::Waves || state.mode==Mode::Waves5) wavesTick(now);
    else wifiTick(now);
}
}
