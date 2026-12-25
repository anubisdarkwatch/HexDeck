// HEXDECK H2 radio module: Zigbee, Thread and long-range Bluetooth for a HEXDECK.
// Made for Elecrow's ESP32-H2 wireless module in a CrowPanel Advanced, and fine
// on any ESP32-H2 board with 4 MB of flash. It only listens, never transmits.
//
// Line protocol v1, 115200 baud 8N1, one message per line, on USB and on UART0:
//   module -> host   HXS1 RADIO <board> <version> [zigbee] [far]       (every second)
//   host -> module   HXS1 ASSIST OFF|ZIGBEE|RIDL
// A job ends 10 seconds after its last ASSIST line. While it runs:
//   module -> host   HXS1 ZB <channel> <frames> <energy dBm>
//                    HXS1 ZN <pan> <channel> <source> <rssi> <T|Z>
//                    HXS1 RID <mac> <rssi> <25-byte Remote ID message as hex> L
// The host can drive a C5 scanner at the same time; that one says HELLO.
#include <Arduino.h>
#include "Version.h"
#include "Arsenal.h"
#include "Live.h"
#include "LongRange.h"
#include "Mesh154.h"

constexpr const char *BoardName="ESP32-H2";
constexpr int LinkTx=24, LinkRx=23;          // UART0, "U1TXD" and "U1RXD" on Elecrow's module
constexpr int LedPin=25;                     // blue user LED on Elecrow's module
constexpr uint32_t Patience=10000;

enum class Job : uint8_t { Off, Zigbee, Drones };
Job job=Job::Off, wanted=Job::Off;
uint32_t wantedAt=0, eventAt=0;
bool meshBroken=false;

struct Port { Stream *io; char line[64]; int length=0; };
Port ports[2];
Print *host=nullptr;                         // the port that asked

void put(const char *fmt,...) __attribute__((format(printf,1,2)));
void put(const char *fmt,...) {
    if (!host) return;
    char line[120];
    va_list args; va_start(args,fmt); vsnprintf(line,sizeof(line),fmt,args); va_end(args);
    host->print(line);
}
void hello(Print &io) {
    io.printf("HXS1 RADIO %s %s%s%s\n",BoardName,HEXDECK_VERSION,meshBroken?"":" zigbee",longrange::failed?"":" far");
}
void handle(Port &p) {
    // Bootloader text or line noise may come before the first message.
    const char *s=strstr(p.line,"HXS1 ASSIST ");
    if (!s) return;
    s+=12;
    wanted=!strncmp(s,"ZIGBEE",6)?Job::Zigbee:!strncmp(s,"RIDL",4)?Job::Drones:Job::Off;
    wantedAt=millis(); host=p.io;
}
void poll(Port &p) {
    while (p.io->available()) {
        int c=p.io->read();
        if (c=='\r') continue;
        if (c=='\n') { p.line[p.length]=0; handle(p); p.length=0; }
        else if (p.length<int(sizeof(p.line))-1) p.line[p.length++]=c;
        else p.length=0;
    }
}

// The two jobs share one radio, so one is shut down before the other starts.
void change(Job next) {
    if (job==Job::Zigbee) mesh154::end();
    if (job==Job::Drones) longrange::stop();
    job=next;
    live::rids.clear();
    bool ok=true;
    if (job==Job::Zigbee) { ok=mesh154::begin(); meshBroken=!ok; }
    if (job==Job::Drones) ok=longrange::start(true);
    if (!ok) job=wanted=Job::Off;
}
void work(uint32_t now) {
    if (wanted!=Job::Off && now-wantedAt>Patience) wanted=Job::Off;
    if (job!=wanted) change(wanted);
    if (job==Job::Zigbee)
        mesh154::tick(now,[&](const arsenal::Mesh &m,int channel,int rssi) {
            put("HXS1 ZN %04x %d %04x %d %c\n",m.pan,channel,m.source,rssi,m.thread?'T':'Z');
            eventAt=now;
        },[](int channel,uint32_t frames,int level) {
            put("HXS1 ZB %d %lu %d\n",channel,(unsigned long)frames,level);
        });
    live::Rid r;
    while (job==Job::Drones && live::rids.take(r)) {
        char hex[2*sizeof(r.message)+1];
        for (unsigned i=0;i<sizeof(r.message);++i) sprintf(hex+2*i,"%02x",r.message[i]);
        put("HXS1 RID %02x:%02x:%02x:%02x:%02x:%02x %d %s%s\n",r.mac[0],r.mac[1],r.mac[2],r.mac[3],r.mac[4],r.mac[5],r.rssi,hex,r.link==live::LongRange?" L":"");
        eventAt=now;
    }
}
// Two short blinks a second at rest, an even blink at work, a flash on a find.
void ledTick(uint32_t now) {
    uint32_t t=now%1000;
    bool on=job==Job::Off?t<40 || (t>=180 && t<220):t<500;
    if (eventAt && now-eventAt<120) on=(now/30)%2;
    digitalWrite(LedPin,on);
}

void setup() {
    pinMode(LedPin,OUTPUT);
    Serial.begin(115200);
    Serial.setTxTimeoutMs(0);                // never stall when no one is listening on USB
    Serial0.begin(115200,SERIAL_8N1,LinkRx,LinkTx);
    ports[0].io=&Serial;
    ports[1].io=&Serial0;
}
void loop() {
    uint32_t now=millis();
    static uint32_t helloAt=0;
    if (now-helloAt>=1000) { helloAt=now; hello(Serial); hello(Serial0); }
    for (auto &p:ports) poll(p);
    work(now);
    ledTick(now);
    delay(2);
}
