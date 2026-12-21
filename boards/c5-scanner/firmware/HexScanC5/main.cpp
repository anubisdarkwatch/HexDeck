// HEXDECK C5 scanner: a dual-band (2.4 + 5 GHz) Wi-Fi survey radio for HEXDECK.
// It scans without pause and answers a HEXDECK over USB or a 3-wire UART link.
//
// Line protocol v1, 115200 baud 8N1, one message per line:
//   scanner -> host   HXS1 HELLO <board> <version> 2.4+5           (every second)
//                     HXS1 BEGIN <seq>
//                     HXS1 AP <bssid> <channel> <rssi> <auth> <ssid as hex, or ->
//                     HXS1 END <seq> <count>   or   HXS1 FAIL <seq>
//   host -> scanner   HXS1 SCAN <seq> <host name>
// A SCAN request is answered with the next scan that finishes, on the port it came in on.
#include <WiFi.h>
#include <esp_wifi.h>
#include <algorithm>
#include "Board.h"
#include "Scan.h"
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
Port ports[2];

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
    if (now<flashUntil) { led(60,4,0); return; }
#if defined(HEXSCAN_XIAO)
    led(0,0,(now/500)%2 && state.scanning);    // slow blink while scanning
#else
    int phase=(now/8)%256, level=phase<128 ? phase : 255-phase;
    led(level/6,level/10,0);
#endif
}

// ---- protocol ----
void hello(Stream &io) {
    io.printf("HXS1 HELLO %s %s 2.4+5\n",BoardName,Version);
}

void send(Stream &io,uint32_t seq) {
    io.printf("HXS1 BEGIN %lu\n",(unsigned long)seq);
    char hex[67];
    for (int i=0;i<state.count;++i) {
        const Net &n=state.nets[i];
        int len=strlen(n.ssid);
        if (!len) strcpy(hex,"-");
        for (int k=0;k<len;++k) sprintf(hex+2*k,"%02x",(uint8_t)n.ssid[k]);
        io.printf("HXS1 AP %02x:%02x:%02x:%02x:%02x:%02x %u %d %u %s\n",
            n.bssid[0],n.bssid[1],n.bssid[2],n.bssid[3],n.bssid[4],n.bssid[5],
            n.channel,n.rssi,n.auth,hex);
    }
    io.printf("HXS1 END %lu %d\n",(unsigned long)seq,state.count);
}

void handle(Port &p,char *line) {
    // HXS1 SCAN <seq> <host name...>
    if (strncmp(line,"HXS1 SCAN ",10)) return;
    char *end;
    p.seq=strtoul(line+10,&end,10);
    p.waiting=true;
    while (*end==' ') ++end;
    snprintf(state.host,sizeof(state.host),"%s",*end ? end : "HEXDECK");
    state.hostAt=millis();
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
void startScan() {
    WiFi.scanNetworks(true,true,true,ChannelTime);
    state.scanning=true;
    state.startedAt=millis();
}

void finishScan(int found) {
    uint32_t now=millis();
    state.scanning=false;
    state.lastDuration=now-state.startedAt;
    ++state.seq;
    if (found<0) {
        for (auto &p:ports) if (p.waiting) { p.io->printf("HXS1 FAIL %lu\n",(unsigned long)p.seq); p.waiting=false; }
        return;
    }
    int n=std::min(found,MaxNets);
    // Keep the strongest networks if there are more than fit.
    static int order[256];
    int total=std::min(found,256);
    for (int i=0;i<total;++i) order[i]=i;
    std::sort(order,order+total,[](int a,int b){ return WiFi.RSSI(a)>WiFi.RSSI(b); });
    state.band24=state.band5=0;
    for (int k=0;k<n;++k) {
        int i=order[k];
        Net &net=state.nets[k];
        memcpy(net.bssid,WiFi.BSSID(i),6);
        net.channel=WiFi.channel(i);
        net.rssi=WiFi.RSSI(i);
        net.auth=WiFi.encryptionType(i);
        snprintf(net.ssid,sizeof(net.ssid),"%s",WiFi.SSID(i).c_str());
        ++(net.channel>14 ? state.band5 : state.band24);
    }
    state.count=n;
    state.finishedAt=now;
    WiFi.scanDelete();
    for (auto &p:ports) if (p.waiting) { send(*p.io,p.seq); p.waiting=false; }
}

void setup() {
    Serial.begin(115200);
    Serial.setTxTimeoutMs(0);          // never stall when no one is listening on USB
    uart.begin(115200,SERIAL_8N1,LinkRx,LinkTx);
    ports[0].io=&Serial;
    ports[1].io=&uart;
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
    startScan();
}

void loop() {
    uint32_t now=millis();
    static uint32_t lastHello=0;
    if (now-lastHello>=1000) {
        lastHello=now;
        hello(Serial);
        hello(uart);
    }
    for (auto &p:ports) poll(p);
    if (state.scanning) {
        int found=WiFi.scanComplete();
        if (found!=WIFI_SCAN_RUNNING) {
            finishScan(found);
            startScan();
        }
    } else startScan();
    ledTick(now);
#if defined(HEXSCAN_TDONGLE)
    screen::tick(now);
#else
    delay(2);
#endif
}
