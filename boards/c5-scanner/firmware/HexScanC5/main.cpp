// HEXDECK C5 scanner: a dual-band (2.4 + 5 GHz) Wi-Fi survey radio for HEXDECK.
// It scans without pause and answers a HEXDECK over USB, a 3-wire UART link or
// Bluetooth (Air.h).
//
// Between surveys a HEXDECK 2.0 can ask it to listen instead; see Modes.h.
//
// Line protocol v1, 115200 baud 8N1, one message per line:
//   scanner -> host   HXS1 HELLO <board> <version> 2.4+5 modes names cams   (every second)
//                     HXS1 BEGIN <seq>
//                     HXS1 AP <bssid> <channel> <rssi> <auth> <ssid as hex, or -> [w]   w: WPS on
//                     HXS1 END <seq> <count>   or   HXS1 FAIL <seq>
//   host -> scanner   HXS1 SCAN <seq> <host name>
//                     HXS1 HI <host name>      keeps a Bluetooth link open
//                     HXS1 MODE SCAN|SNIFF|SNIFF5|NAMES|NAMES5|RID|RIDL|CAMS|ZIGBEE|TRACK <bssid> <channel>
// A mode ends 10 seconds after its last MODE line, or at once on a SCAN request.
// While it runs:
//   scanner -> host   HXS1 STAT <channel> <frames> <deauths>
//                     HXS1 DEAUTH <channel> <rssi> <D|A> <from> <bssid> <to> <reason>
//                     HXS1 NAME <channel> <rssi> <bssid> <ssid as hex>
//                     HXS1 RID <mac> <rssi> <25-byte Remote ID message as hex> [L]   L: long-range Bluetooth
//                     HXS1 CAM <sign> <channel> <rssi> <mac>
//                     HXS1 ZB <channel> <frames> <energy dBm>
//                     HXS1 ZN <pan> <channel> <source> <rssi> <T|Z>
//                     HXS1 TRK <rssi>
// A GPS receiver wired to the scanner is passed on as HXS1 GPS <NMEA sentence>.
// A SCAN request is answered with the next scan that finishes, on the port it came in on.
#include <WiFi.h>
#include <esp_wifi.h>
#include <algorithm>
#include "Board.h"
#include "Scan.h"
#include "Air.h"
#include "Modes.h"
#if defined(HEXSCAN_TDONGLE)
#include "Screen.h"
#endif

ScanState state;
HardwareSerial &uart=Serial1;
constexpr uint32_t ChannelTime=150;   // ms per channel, passive

struct Port {
    Stream *io;
    char line[96];
    int length=0;
    bool waiting=false;   // a SCAN request is open
    uint32_t seq=0;       // its sequence number
};
Port ports[3];                     // USB, UART, Bluetooth
uint32_t wiredAt=0;                // last request over a wire

// ---- LEDs ----
void led(uint8_t r,uint8_t g,uint8_t b) {
#if defined(HEXSCAN_XIAO)
    digitalWrite(LedPin,(r|g|b) ? HIGH : LOW);
#elif defined(HEXSCAN_DEVKIT)
    rgbLedWrite(RgbPin,r,g,b);
#elif defined(HEXSCAN_TDONGLE)
    auto out=[](uint8_t v) {
        for (int i=7;i>=0;--i) {
            digitalWrite(LedData,(v>>i)&1);
            digitalWrite(LedClock,HIGH);
            digitalWrite(LedClock,LOW);
        }
    };
    for (int i=0;i<4;++i) out(0);
    out(0xE0|4); out(b); out(g); out(r);
    for (int i=0;i<4;++i) out(0xFF);
#endif
}

// Dim gold breathing while scanning; a red flash when a host takes a result.
void ledTick(uint32_t now) {
    static uint32_t flashUntil=0, last=0;
    if (now-last<20) return;
    last=now;
    if (state.hostAt && now-state.hostAt<150) flashUntil=now+150;
    if (state.alertAt && now-state.alertAt<150) flashUntil=now+150;
    if (now<flashUntil) { led(60,4,0); return; }
#if defined(HEXSCAN_XIAO)
    led(0,0,(now/500)%2);    // slow blink while scanning
#else
    int phase=(now/8)%256, level=phase<128 ? phase : 255-phase;
    led(level/6,level/10,0);
#endif
}

// ---- protocol ----
void hello(Stream &io) {
    io.printf("HXS1 HELLO %s %s 2.4+5 modes names cams\n",BoardName,Version);
}

void send(Stream &io,uint32_t seq) {
    io.printf("HXS1 BEGIN %lu\n",(unsigned long)seq);
    char hex[67];
    for (int i=0;i<state.count;++i) {
        const Net &n=state.nets[i];
        int len=strlen(n.ssid);
        if (!len) strcpy(hex,"-");
        for (int k=0;k<len;++k) sprintf(hex+2*k,"%02x",(uint8_t)n.ssid[k]);
        io.printf("HXS1 AP %02x:%02x:%02x:%02x:%02x:%02x %u %d %u %s%s\n",
            n.bssid[0],n.bssid[1],n.bssid[2],n.bssid[3],n.bssid[4],n.bssid[5],
            n.channel,n.rssi,n.auth,hex,n.wps?" w":"");
    }
    io.printf("HXS1 END %lu %d\n",(unsigned long)seq,state.count);
}

void handle(Port &p,char *line) {
    if (!strncmp(line,"HXS1 HI ",8)) {
        snprintf(state.host,sizeof(state.host),"%s",line+8);
        state.linkAt=millis();
        return;
    }
    if (p.io!=&air::link && !strncmp(line,"HXS1 ",5)) wiredAt=millis();
    if (!strncmp(line,"HXS1 MODE ",10)) {
        modes::request(line+10,*p.io,millis(),p.io==&air::link);
        if (!state.host[0]) strcpy(state.host,"HEXDECK");
        if (modes::wanted!=Mode::Scan) state.linkAt=millis();
        return;
    }
    // HXS1 SCAN <seq> <host name...>
    if (strncmp(line,"HXS1 SCAN ",10)) return;
    char *end;
    p.seq=strtoul(line+10,&end,10);
    p.waiting=true;
    modes::wanted=Mode::Scan;
    while (*end==' ') ++end;
    snprintf(state.host,sizeof(state.host),"%s",*end ? end : "HEXDECK");
    state.hostAt=state.linkAt=millis();
}

void poll(Port &p) {
    while (p.io->available()) {
        int c=p.io->read();
        if (c=='\r') continue;
        if (c=='\n') {
            p.line[p.length]=0;
            handle(p,p.line);
            p.length=0;
        } else if (p.length<(int)sizeof(p.line)-1) p.line[p.length++]=c;
        else p.length=0;
    }
}

// ---- scanning ----
// With a Bluetooth link a survey goes one channel at a time, with a pause after
// each for the link. Otherwise the driver does all channels in one go.
constexpr uint8_t channels[]={1,2,3,4,5,6,7,8,9,10,11,12,13,36,40,44,48,52,56,60,64,
                              100,104,108,112,116,120,124,128,132,136,140,144,149,153,157,161,165};
constexpr uint32_t Pause=60;           // longer than the link's 50 ms rhythm
int step=-1;                           // index into channels, or -1: all in one go
uint32_t pausedAt=0;                   // 0: a channel is being heard
Net draft[MaxNets];                    // the survey so far
int drafted=0, heardChannels=0;

void scanStep() {
    pausedAt=0;
    WiFi.scanNetworks(true,true,true,ChannelTime,step<0?0:channels[step]);
}
void startScan() {
    step=air::linked()?0:-1;
    drafted=heardChannels=0;
    state.scanning=true;
    state.startedAt=millis();
    scanStep();
}
// Adds the driver's results to the draft: each network once, the strongest if
// there are more than fit.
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
// Call when the driver has finished. True when the whole survey is done.
bool scanNext(int found) {
    uint32_t now=millis();
    if (!pausedAt) {
        if (found>=0) { ++heardChannels; gather(found); }
        WiFi.scanDelete();
        if (step<0) return true;
        pausedAt=now?now:1;
    }
    if (step+1>=int(sizeof(channels))) return true;
    if (now-pausedAt<Pause) return false;
    ++step;
    scanStep();
    return false;
}
void finishScan() {
    uint32_t now=millis();
    state.scanning=false;
    state.lastDuration=now-state.startedAt;
    ++state.seq;
    if (!heardChannels) {
        for (auto &p:ports) if (p.waiting) { p.io->printf("HXS1 FAIL %lu\n",(unsigned long)p.seq); p.waiting=false; }
        return;
    }
    std::sort(draft,draft+drafted,[](const Net &a,const Net &b){ return a.rssi>b.rssi; });
    state.band24=state.band5=0;
    for (int i=0;i<drafted;++i) {
        state.nets[i]=draft[i];
        ++(draft[i].channel>14 ? state.band5 : state.band24);
    }
    state.count=drafted;
    state.finishedAt=now;
    for (auto &p:ports) if (p.waiting) { send(*p.io,p.seq); p.waiting=false; }
}

// ---- GPS relay ----
#if defined(HEXSCAN_GPS)
// Listens on one pin, then the other, until sentences arrive. Never transmits,
// so the GPS module's TX and RX may be wired either way round.
void gpsTick(uint32_t now) {
    static char line[100];
    static int length=0, pin=GpsB;
    static uint32_t tried=0, heardAt=0;
    if ((!tried || now-tried>2600) && (!heardAt || now-heardAt>6000)) {
        tried=now?now:1; pin=pin==GpsA?GpsB:GpsA; length=0;
        Serial0.end();
        pinMode(pin==GpsA?GpsB:GpsA,INPUT);
        Serial0.setRxBufferSize(1024);
        Serial0.begin(9600,SERIAL_8N1,pin,-1);
    }
    state.gps=heardAt && now-heardAt<5000;
    while (Serial0.available()) {
        int c=Serial0.read();
        if (c=='\r') continue;
        if (c!='\n') { if (length<int(sizeof(line))-1) line[length++]=c; else length=0; continue; }
        line[length]=0; length=0;
        static arsenal::Fix fix;
        if (!arsenal::nmea(fix,line,now)) continue;
        heardAt=now;
        const char *kind=line+3;               // HEXDECK reads only these three
        if (!strncmp(kind,"RMC",3) || !strncmp(kind,"GGA",3) || !strncmp(kind,"GSV",3))
            for (auto &p:ports) p.io->printf("HXS1 GPS %s\n",line);
    }
}
#else
void gpsTick(uint32_t) {}
#endif

// ---- radio ----
// Runs surveys back to back, or the mode the host keeps asking for.
void radioTick(uint32_t now) {
    static uint32_t stopping=0;
    if (modes::wanted!=Mode::Scan && now-modes::wantedAt>modes::Patience) modes::wanted=Mode::Scan;
    if (state.mode!=Mode::Scan) {
        if (state.mode!=modes::wanted) modes::leave();
        else { modes::tick(now); return; }
    }
    if (state.scanning) {
        int found=WiFi.scanComplete();
        if (modes::wanted!=Mode::Scan) {
            // Cut the running survey short and wait for the driver to let go.
            if (!stopping) { stopping=now?now:1; esp_wifi_scan_stop(); }
            if (found==WIFI_SCAN_RUNNING && now-stopping<1500) return;
            WiFi.scanDelete();
            state.scanning=false;
        } else if (stopping) {                 // the host changed its mind meanwhile
            if (found==WIFI_SCAN_RUNNING && now-stopping<1500) return;
            WiFi.scanDelete();
            state.scanning=false; stopping=0;
        } else if (found!=WIFI_SCAN_RUNNING || pausedAt) {
            if (!scanNext(found)) return;
            finishScan();
        } else return;
    }
    stopping=0;
    if (modes::wanted!=Mode::Scan) modes::enter(modes::wanted,now);
    else if (!air::hold(now,wiredAt && now-wiredAt<30000)) startScan();
    state.air=!air::linked()?air::windowAt?1:0:air::greeted?3:2;
}

void setup() {
    Serial.begin(115200);
    Serial.setTxTimeoutMs(0);          // never stall when no one is listening on USB
    uart.begin(115200,SERIAL_8N1,LinkRx,LinkTx);
    ports[0].io=&Serial;
    ports[1].io=&uart;
    ports[2].io=&air::link;
#if defined(HEXSCAN_XIAO)
    pinMode(LedPin,OUTPUT);
#elif defined(HEXSCAN_TDONGLE)
    pinMode(LedClock,OUTPUT); pinMode(LedData,OUTPUT);
    pinMode(ButtonPin,INPUT_PULLUP);
    screen::begin();
#endif
    led(0,0,0);
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    WiFi.setBandMode(WIFI_BAND_MODE_AUTO);
    air::start();
    startScan();
}

void loop() {
    uint32_t now=millis();
    static uint32_t lastHello=0;
    if (now-lastHello>=1000) {
        lastHello=now;
        hello(Serial);
        hello(uart);
        if (air::linked()) hello(air::link);
    }
    for (auto &p:ports) poll(p);
    air::tick(now);
    gpsTick(now);
    radioTick(now);
    ledTick(now);
#if defined(HEXSCAN_TDONGLE)
    screen::tick(now);
#else
    delay(2);
#endif
}
