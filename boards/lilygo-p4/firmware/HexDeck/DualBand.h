#pragma once
// Link to a HEXDECK C5 scanner (boards/c5-scanner) for dual-band Wi-Fi surveys.
// The scanner is an ESP32-C5 board that hears 2.4 and 5 GHz. It says HELLO
// every second and answers "HXS1 SCAN <seq> <host>" with its next finished scan.
// Scanner 2.0 adds modes: "HXS1 MODE <mode>" makes it listen for deauths, drones,
// Zigbee or one access point until the mode stops being repeated. Scanner 2.2
// also reports which radio uses which network name, and 2.3 finds roadside
// cameras and hears long-range Bluetooth Remote ID.
// An ESP32-H2 module (boards/h2-module) is a helper with no Wi-Fi. It says RADIO
// instead of HELLO, takes ASSIST instead of MODE, and works next to a scanner.
// The same UART also takes a GPS receiver's NMEA sentences, straight from the
// module or relayed by the scanner.
//
// The board header picks the transports:
//   HEXDECK_LINK_A, HEXDECK_LINK_B   UART pins at 115200 baud. The link tries
//                                     both orientations until it hears HELLO,
//                                     or GPS, so TX and RX may be wired either way.
//   HEXDECK_LINK_FIXED                B can only be an input: A is TX, B is RX.
//   HEXDECK_SLOT_A, HEXDECK_SLOT_B    UART pins of a slot for a plug-in radio
//                                     module. Listens on each in turn, and only
//                                     sends after it has heard one.
//   HEXDECK_LINK_USB                  USB host port (ESP32-S3 / P4): talks to
//                                     the C5's USB serial, e.g. a T-Dongle-C5.
//   HEXDECK_LINK_AIR                  Bluetooth, for a scanner 2.7 or later on any
//                                     USB charger. AirLink.h does the radio work.
//                                     Up to three that know SHARE split the channels:
//                                     one hears 2.4 GHz, the others 5 GHz.
//   HEXDECK_LINK_POWER                Statement that turns on the ports' 5 V.
// With none of them, the link is never present and HEXDECK scans on its own radio.
#ifdef ARDUINO
#include <Arduino.h>
#endif
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include <atomic>
#include "Live.h"
#if defined(HEXDECK_LINK_USB)
#include <usb/usb_host.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#endif

namespace dualband {
constexpr int Max=128;
struct Line { char text[120]; int length=0; };
constexpr char Bands[]="2.4 + 5 GHz";
struct Result { char name[33], address[18]; int rssi, channel; uint8_t auth; bool wps; };
inline Result results[Max];
inline int resultCount=0;
inline char scanner[24]="";          // board name from the last HELLO
inline uint32_t heardAt=0;
enum class State { Idle, Waiting, Done, Failed };
inline State state=State::Idle;
inline uint32_t seq=0, startedAt=0;
enum class Port : uint8_t { Uart, Usb, Slot, Air, Air2, Air3 };
inline Port scannerPort=Port::Uart;  // where the last HELLO came in
inline uint32_t wiredAt=0;           // last HELLO over a wire: it goes before Bluetooth
inline bool modes=false;             // the scanner takes MODE commands
inline bool names=false;             // MODE NAMES among them
inline bool cams=false;              // MODE CAMS and long-range Remote ID
inline bool room=false;              // MODE ROOM: cameras, microphones and the like
inline bool wave=false;              // MODE WAVE: the spectrum
inline bool fpv=false;               // MODE FPV: analog video
inline bool split=false;             // it can share the work with others: SHARE
inline char helper[24]="";           // a radio module's name from its last RADIO line
inline uint32_t helperAt=0;
inline Port helperPort=Port::Slot;
inline bool helperMesh=false, helperFar=false;   // it does ZIGBEE, and RIDL
inline bool pretend=false;           // demo mode: a made-up scanner; real ones are ignored
inline uint32_t uartHeardAt=0;       // last good line on the UART, scanner or GPS

// What the scanner reports in its listening modes.
struct Zigbee { uint16_t pan, source; uint8_t channel; int8_t rssi; bool thread; };
inline live::Queue<Zigbee,16> meshes;
struct Energy { uint32_t frames=0; int8_t dbm=-100; uint32_t at=0; };
inline Energy energy[16];            // channels 11-26
inline int trackRssi=0;
inline uint32_t trackAt=0;

// One sweep of a band: 100 levels from low to high frequency, 1 dB apart, where
// 8 is the noise floor and 0 was not heard. 2.4 GHz runs from 2402 to 2482 MHz;
// 5 GHz has four levels per 20 MHz channel, 36 to 165, without the gaps.
constexpr int Levels=100;
constexpr uint8_t Channels5[]={36,40,44,48,52,56,60,64,100,104,108,112,116,120,124,128,132,136,140,144,149,153,157,161,165};
// For the video search the channels are those below, and the last 20 levels are empty.
constexpr uint8_t ChannelsVideo[]={100,104,108,112,116,120,124,128,132,136,140,144,149,153,157,161,165,169,173,177};
struct Sweep { uint8_t level[Levels]; bool five, video; };
// An analog video transmitter: dB above the quiet; sure: its picture lines were
// found, 525 or 625 of them. Otherwise it only sounds like one.
struct Video { uint16_t mhz, lines; uint8_t db; bool sure; };
inline live::Queue<Video,16> videos;
inline live::Queue<Sweep,8> sweeps;
inline int waveFault=0;              // the scanner's radio gave no samples: its reason

// ---- USB host: minimal CDC-ACM reader for the C5's USB-Serial-JTAG ----
#if defined(HEXDECK_LINK_USB)
namespace usb {
inline usb_host_client_handle_t client=nullptr;
inline usb_device_handle_t device=nullptr;
inline usb_transfer_t *in=nullptr, *out=nullptr;
inline volatile uint8_t newAddress=0;
inline volatile bool gone=false, outBusy=false;
inline int interface=-1;
inline uint8_t inEp=0, outEp=0;
inline uint16_t inSize=64;
inline uint8_t ring[4096];
inline volatile uint32_t head=0, tail=0;
inline portMUX_TYPE lock=portMUX_INITIALIZER_UNLOCKED;

inline void received(usb_transfer_t *t) {
    if (t->status==USB_TRANSFER_STATUS_COMPLETED) {
        portENTER_CRITICAL(&lock);
        for (int i=0;i<t->actual_num_bytes;++i) {
            if (head-tail<sizeof(ring)) ring[head++%sizeof(ring)]=t->data_buffer[i];
        }
        portEXIT_CRITICAL(&lock);
    }
    if (!gone && device && t->status!=USB_TRANSFER_STATUS_NO_DEVICE && t->status!=USB_TRANSFER_STATUS_CANCELED)
        usb_host_transfer_submit(t);
}
inline void sent(usb_transfer_t *) { outBusy=false; }
inline void event(const usb_host_client_event_msg_t *msg,void *) {
    if (msg->event==USB_HOST_CLIENT_EVENT_NEW_DEV) newAddress=msg->new_dev.address;
    else if (msg->event==USB_HOST_CLIENT_EVENT_DEV_GONE) gone=true;
}
inline void close() {
    if (!device) return;
    if (interface>=0) usb_host_interface_release(client,device,interface);
    if (in) { usb_host_transfer_free(in); in=nullptr; }
    if (out) { usb_host_transfer_free(out); out=nullptr; }
    usb_host_device_close(client,device);
    device=nullptr; interface=-1; outBusy=false;
}
// Find the CDC data interface (class 0x0A) and its bulk endpoints. DTR/RTS are
// never touched: on ESP32 USB serial they drive the chip's reset and boot pins.
inline void open(uint8_t address) {
    if (usb_host_device_open(client,address,&device)!=ESP_OK) { device=nullptr; return; }
    const usb_config_desc_t *config;
    if (usb_host_get_active_config_descriptor(device,&config)!=ESP_OK) { close(); return; }
    const uint8_t *p=(const uint8_t *)config, *end=p+config->wTotalLength;
    int current=-1, cls=-1;
    uint8_t epIn=0, epOut=0; uint16_t size=64;
    while (p+2<=end && p[0]>=2 && p+p[0]<=end) {
        if (p[1]==USB_B_DESCRIPTOR_TYPE_INTERFACE && p[0]>=9) {
            if (cls==0x0A && epIn && epOut) break;
            current=p[2]; cls=p[5]; epIn=epOut=0;
        } else if (p[1]==USB_B_DESCRIPTOR_TYPE_ENDPOINT && p[0]>=7 && cls==0x0A && (p[3]&3)==2) {
            if (p[2]&0x80) { epIn=p[2]; size=p[4]|(p[5]<<8); }
            else epOut=p[2];
        }
        p+=p[0];
    }
    if (cls!=0x0A || !epIn || !epOut || usb_host_interface_claim(client,device,current,0)!=ESP_OK) { close(); return; }
    interface=current; inEp=epIn; outEp=epOut; inSize=size;
    usb_host_transfer_alloc(inSize,0,&in);
    usb_host_transfer_alloc(256,0,&out);
    if (!in || !out) { close(); return; }
    in->device_handle=device; in->bEndpointAddress=inEp; in->num_bytes=inSize; in->callback=received;
    out->device_handle=device; out->bEndpointAddress=outEp; out->callback=sent;
    usb_host_transfer_submit(in);
}
inline void hostTask(void *) {
    for (;;) {
        uint32_t flags;
        usb_host_lib_handle_events(portMAX_DELAY,&flags);
        if (flags&USB_HOST_LIB_EVENT_FLAGS_NO_CLIENTS) usb_host_device_free_all();
    }
}
inline void clientTask(void *) {
    usb_host_client_config_t config={};
    config.is_synchronous=false;
    config.max_num_event_msg=5;
    config.async.client_event_callback=event;
    if (usb_host_client_register(&config,&client)!=ESP_OK) { vTaskDelete(nullptr); return; }
    for (;;) {
        usb_host_client_handle_events(client,pdMS_TO_TICKS(20));
        if (gone) { close(); gone=false; }
        if (newAddress && !device) { uint8_t a=newAddress; newAddress=0; open(a); }
    }
}
inline void begin() {
    usb_host_config_t config={};
    config.intr_flags=ESP_INTR_FLAG_LEVEL1;
    if (usb_host_install(&config)!=ESP_OK) return;
    xTaskCreate(hostTask,"usbhost",4096,nullptr,5,nullptr);
    xTaskCreate(clientTask,"usbcdc",4096,nullptr,5,nullptr);
}
inline int read() {
    int c=-1;
    portENTER_CRITICAL(&lock);
    if (head!=tail) c=ring[tail++%sizeof(ring)];
    portEXIT_CRITICAL(&lock);
    return c;
}
inline void write(const char *s) {
    if (!device || !out || outBusy) return;
    int n=std::min<int>(strlen(s),256);
    memcpy(out->data_buffer,s,n);
    out->num_bytes=n;
    outBusy=true;
    if (usb_host_transfer_submit(out)!=ESP_OK) outBusy=false;
}
}
#endif

// ---- UART ----
#if defined(HEXDECK_LINK_A)
namespace uart {
inline bool swapped=false, slow=false;
inline uint32_t tried=0;
inline void start() {
    Serial1.end();
    int rx=swapped?HEXDECK_LINK_A:HEXDECK_LINK_B, tx=swapped?HEXDECK_LINK_B:HEXDECK_LINK_A;
    Serial1.setRxBufferSize(4096);      // screens may take 100 ms to draw
    Serial1.begin(slow?9600:115200,SERIAL_8N1,rx,tx);
    tried=millis();
}
// Scanners talk at 115200 baud, most GPS modules at 9600. Try both, each way round.
inline void next() {
#if defined(HEXDECK_LINK_FIXED)
    slow=!slow;
#else
    swapped=!swapped;
    if (!swapped) slow=!slow;
#endif
    start();
}
}
#endif

// ---- module slot ----
#if defined(HEXDECK_SLOT_A)
namespace slot {
inline bool swapped=false, heard=false;
inline uint32_t tried=0, heardAt=0;
// Other modules fit the slot too and may drive these pins, so the sending pin
// stays unconnected until a HEXDECK module has been heard.
inline void start() {
    Serial2.end();
    int rx=swapped?HEXDECK_SLOT_A:HEXDECK_SLOT_B, tx=swapped?HEXDECK_SLOT_B:HEXDECK_SLOT_A;
    if (!heard) { pinMode(tx,INPUT); tx=-1; }
    Serial2.setRxBufferSize(4096);
    Serial2.begin(115200,SERIAL_8N1,rx,tx);
    tried=millis();
}
inline void answered() {
    heardAt=millis();
    if (!heard) { heard=true; start(); }
}
}
#endif

// ---- Bluetooth ----
// The parts that need no radio: who is near, who is paired, and the bytes that
// arrived. AirLink.h fills these in from the Bluetooth task.
#if defined(HEXDECK_LINK_AIR)
namespace air {
// The service of boards/c5-scanner's Air.h, as it is sent: last byte first.
constexpr uint8_t Service[16]={0x66,0xb7,0x4d,0xd8,0x36,0x27,0xaf,0xb7,0x29,0x41,0xfb,0x79,0xbf,0x2e,0xa1,0x2c};
struct Scanner { uint8_t mac[6]; uint8_t type; char name[12]; };     // mac as the stack has it, last byte first
struct Seen { Scanner who; int rssi; uint32_t at; };
enum class Link : uint8_t { Off, Trying, Up };
constexpr int Slots=3;               // the Bluetooth stack holds no more
#ifndef HEXDECK_LINK_RING
#define HEXDECK_LINK_RING 16384          // a power of two; holds a whole survey, should the screen be busy
#endif
struct Slot {
    Scanner who{};
    bool paired=false;               // who is set
    std::atomic<Link> link{Link::Off};
    volatile char where=0;           // the last failure: step and code, see AirLink.h
    volatile int code=0, tries=0, lasted=0, rssi=0;
    Line line;
    // From its last HELLO.
    char board[24]=""; uint32_t heardAt=0; bool can[7]{};
    int track=0; uint32_t trackAt=0;       // how strong it hears the target of MODE TRACK
    uint8_t ring[HEXDECK_LINK_RING];
    std::atomic<uint32_t> head{0}, tail{0};
    void received(const uint8_t *p,int n) {
        for (int i=0;i<n && head-tail<sizeof(ring);++i) { ring[head%sizeof(ring)]=p[i]; ++head; }
    }
    int read() {
        if (head==tail) return -1;
        int c=ring[tail%sizeof(ring)];
        ++tail;
        return c;
    }
};
inline Slot slots[Slots];
inline int paired() { int n=0; for (auto &s:slots) n+=s.paired; return n; }
inline bool looking=false;           // the pairing screen is open
inline live::Queue<Seen,8> heard;    // adverts of scanners
constexpr int Most=6;
inline Seen near[Most];
inline int count=0;
inline void (*send)(int slot,const char *line)=nullptr;

// An advert is a scanner's if it names the service. Called on the Bluetooth task.
inline bool advert(const uint8_t *p,int n,Seen &s) {
    bool ours=false;
    s.who.name[0]=0;
    for (int i=0;i+1<n && p[i] && i+1+p[i]<=n;i+=1+p[i]) {
        const uint8_t type=p[i+1], *body=p+i+2;
        const int size=p[i]-1;
        if (type==6 || type==7) { for (int k=0;k+16<=size;k+=16) ours|=!memcmp(body+k,Service,16); }
        else if (type==8 || type==9) {
            int k=0;
            for (;k<size && k<int(sizeof(s.who.name))-1;++k) s.who.name[k]=body[k]>=32 && body[k]<127?body[k]:'?';
            s.who.name[k]=0;
        }
    }
    if (ours && !s.who.name[0]) strcpy(s.who.name,"C5 scanner");
    return ours;
}
// Keeps the list of scanners nearby, strongest first.
inline void gather(uint32_t now) {
    Seen s;
    while (heard.take(s)) {
        bool mine=false;
        for (auto &p:slots) mine|=p.paired && !memcmp(p.who.mac,s.who.mac,6);
        if (mine) continue;
        int i=0;
        while (i<count && memcmp(near[i].who.mac,s.who.mac,6)) ++i;
        if (i==count) {
            if (count==Most) { if (s.rssi<=near[Most-1].rssi) continue; i=Most-1; } else ++count;
            near[i]=s;
        } else { near[i].rssi+=(s.rssi-near[i].rssi)/3; near[i].at=s.at; }
    }
    for (int i=0;i<count;) if (int32_t(now-near[i].at)>20000) near[i]=near[--count]; else ++i;
    std::sort(near,near+count,[](const Seen &a,const Seen &b) { return a.rssi>b.rssi; });
}
}
inline Port airPort(int slot) { return Port(int(Port::Air)+slot); }
inline int slotOf(Port p) { return int(p)-int(Port::Air); }
#endif
inline bool wireless(Port p) { return p>=Port::Air; }

// ---- protocol ----
inline Line uartLine, usbLine, slotLine;

inline int hexValue(char c) {
    if (c>='0'&&c<='9') return c-'0';
    if (c>='a'&&c<='f') return c-'a'+10;
    if (c>='A'&&c<='F') return c-'A'+10;
    return -1;
}
// Network names travel as hex. out holds 33 bytes.
inline void unhex(char *out,const char *hex) {
    int n=0;
    if (strcmp(hex,"-"))
        for (int i=0;hex[i]&&hex[i+1]&&n<32;i+=2) {
            int hi=hexValue(hex[i]), lo=hexValue(hex[i+1]);
            if (hi<0||lo<0) break;
            out[n++]=char(hi*16+lo);
        }
    out[n]=0;
}
// A survey is done when every scanner that takes part has delivered its part.
struct Part { Port port; bool in, done, failed; int step, all; };
inline Part parts[3]{};
inline bool both() { return parts[1].in; }
// "HXS1 AP <bssid> <channel> <rssi> <auth> <ssid hex or -> [w]"   w: WPS is on
inline void parseAp(char *s) {
    if (resultCount>=Max && !both()) return;
    char *bssid=strtok(s," "), *ch=strtok(nullptr," "), *rssi=strtok(nullptr," "),
         *auth=strtok(nullptr," "), *ssid=strtok(nullptr," "), *flags=strtok(nullptr," ");
    if (!bssid || !ch || !rssi || !auth || !ssid || strlen(bssid)!=17) return;
    Result r;
    snprintf(r.address,sizeof(r.address),"%s",bssid);
    for (char *p=r.address;*p;++p) if (*p>='a'&&*p<='f') *p-=32;   // match WiFi.BSSIDstr()
    r.channel=atoi(ch); r.rssi=atoi(rssi); r.auth=atoi(auth); r.wps=flags && strchr(flags,'w');
    unhex(r.name,ssid);
    if (r.channel<=0) return;
    int at=resultCount;
    if (both()) {                    // each network once, and the strongest if there are too many
        for (int i=0;i<resultCount;++i) if (!strcmp(results[i].address,r.address)) at=i;
        if (at==Max) for (int i=at=0;i<Max;++i) if (results[i].rssi<results[at].rssi) at=i;
        if (at<resultCount && results[at].rssi>=r.rssi) return;
    }
    results[at]=r;
    if (at==resultCount) ++resultCount;
}
inline bool parseMac(const char *s,uint8_t *mac) {
    if (!s || strlen(s)!=17) return false;
    for (int i=0;i<6;++i) {
        int hi=hexValue(s[i*3]), lo=hexValue(s[i*3+1]);
        if (hi<0 || lo<0) return false;
        mac[i]=hi*16+lo;
    }
    return true;
}
// Lines the scanner sends in its listening modes. False if it is none of them.
// second: from the one that helps, whose channel is not shown.
inline bool parseLive(char *s,bool second=false) {
    char *word=strtok(s," "), *f[7]{};
    for (auto &p:f) p=strtok(nullptr," ");
    if (!word) return false;
    if (!strcmp(word,"STAT")) {                 // STAT <channel> <frames> <deauths>
        if (!f[2]) return true;
        if (!second) live::channel=atoi(f[0]);
        live::frames=live::frames+atoi(f[1]); live::kicks=live::kicks+atoi(f[2]);
    } else if (!strcmp(word,"DEAUTH")) {        // DEAUTH <channel> <rssi> <D|A> <from> <bssid> <to> <reason>
        live::Blow b{};
        if (!f[6] || !parseMac(f[3],b.kick.from) || !parseMac(f[4],b.kick.bssid) || !parseMac(f[5],b.kick.to)) return true;
        b.channel=atoi(f[0]); b.rssi=atoi(f[1]); b.kick.disassoc=*f[2]=='A'; b.kick.reason=atoi(f[6]);
        live::blows.put(b);
    } else if (!strcmp(word,"TRICK")) {         // TRICK <ploy> <channel> <rssi> <bssid> <value>
        live::Ruse r{};
        const int ploy=f[4]?atoi(f[0]):0;
        if (ploy<1 || ploy>=int(arsenal::Ploy::Count) || !parseMac(f[3],r.trick.ap)) return true;
        r.trick.ploy=arsenal::Ploy(ploy); r.trick.value=uint16_t(atoi(f[4])); r.channel=atoi(f[1]); r.rssi=atoi(f[2]);
        live::ruses.put(r);
    } else if (!strcmp(word,"RID")) {           // RID <mac> <rssi> <message hex> [L]   L: long range
        live::Rid r{};
        if (!f[2] || strlen(f[2])!=2*sizeof(r.message) || !parseMac(f[0],r.mac)) return true;
        for (unsigned i=0;i<sizeof(r.message);++i) r.message[i]=hexValue(f[2][2*i])*16+hexValue(f[2][2*i+1]);
        r.rssi=atoi(f[1]); r.link=f[3] && *f[3]=='L'?live::LongRange:live::Wifi;
        live::rids.put(r);
    } else if (!strcmp(word,"ZB")) {            // ZB <channel> <frames> <energy dBm>
        int ch=f[2]?atoi(f[0]):0;
        if (ch<11 || ch>26) return true;
        auto &e=energy[ch-11];
        e.frames+=atoi(f[1]); e.dbm=atoi(f[2]); e.at=millis();
        if (!second) live::channel=ch;
    } else if (!strcmp(word,"ZN")) {            // ZN <pan> <channel> <source> <rssi> <T|Z>
        if (!f[4]) return true;
        meshes.put({uint16_t(strtoul(f[0],nullptr,16)),uint16_t(strtoul(f[2],nullptr,16)),
                    uint8_t(atoi(f[1])),int8_t(atoi(f[3])),*f[4]=='T'});
    } else if (!strcmp(word,"NAME")) {          // NAME <channel> <rssi> <bssid> <ssid hex>
        live::Called c{};
        if (!f[3] || !parseMac(f[2],c.mac)) return true;
        c.channel=atoi(f[0]); c.rssi=atoi(f[1]);
        unhex(c.name,f[3]);
        if (c.name[0]) live::calls.put(c);
    } else if (!strcmp(word,"CAM")) {           // CAM <sign> <channel> <rssi> <mac>
        live::Spotted s{};
        int sign=f[3]?atoi(f[0]):0;
        if (sign<1 || sign>=int(arsenal::Sign::Count) || !parseMac(f[3],s.mac)) return true;
        s.sign=arsenal::Sign(sign); s.channel=atoi(f[1]); s.rssi=atoi(f[2]);
        if (s.channel) live::spots.put(s);
    } else if (!strcmp(word,"THING")) {         // THING <kind> <channel> <rssi> <mac>
        live::Found t{};
        const int kind=f[3]?atoi(f[0]):0;
        if (kind<1 || kind>=int(arsenal::Thing::Count) || !parseMac(f[3],t.mac)) return true;
        t.thing=arsenal::Thing(kind); t.channel=atoi(f[1]); t.rssi=atoi(f[2]);
        if (t.channel) live::finds.put(t);
    } else if (!strcmp(word,"WV")) {            // WV <2|5> <gain> <levels>
        Sweep w;
        if (!f[2] || strlen(f[2])!=Levels) return true;
        for (int i=0;i<Levels;++i) w.level[i]=uint8_t(std::clamp(f[2][i]-'0',0,63));
        w.five=*f[0]=='5'; w.video=*f[0]=='V'; waveFault=0;
        sweeps.put(w);
    } else if (!strcmp(word,"FPV")) {           // FPV <MHz> <dB> <1|2> <0|525|625>
        const int mhz=f[3]?atoi(f[0]):0;
        if (mhz<5000 || mhz>6100) return true;
        videos.put({uint16_t(mhz),uint16_t(atoi(f[3])),uint8_t(std::clamp(atoi(f[1]),0,63)),*f[2]=='2'});
    } else if (!strcmp(word,"WVERR")) {         // WVERR <code>
        waveFault=f[0]?atoi(f[0]):0;
    } else if (!strcmp(word,"TRK")) {           // TRK <rssi>
        if (f[0]) { trackRssi=atoi(f[0]); trackAt=millis(); }
    } else return false;
    return true;
}
// While a survey runs. A scanner 2.7 or later reports each channel, and any news
// keeps the survey alive, so a slow link is not mistaken for a dead one.
inline uint32_t newsAt=0;
inline int channelNow=0, channelsAll=0;
inline const char *trouble="";       // why the last survey failed
#if defined(HEXDECK_LINK_AIR)
inline bool near(int slot) { return air::slots[slot].heardAt && millis()-air::slots[slot].heardAt<12000; }
inline void lead(int slot) {
    auto &s=air::slots[slot];
    snprintf(scanner,sizeof(scanner),"%s",s.board);
    heardAt=s.heardAt; scannerPort=airPort(slot);
    modes=s.can[0]; names=s.can[1]; cams=s.can[2]; wave=s.can[3]; fpv=s.can[4]; split=s.can[5]; room=s.can[6];
}
// The wireless scanners that are there and know how to share. The work is
// divided when the leading one is among them.
inline bool member(int slot) { return near(slot) && air::slots[slot].can[5]; }
inline int team() {
    if (pretend || !wireless(scannerPort) || !member(slotOf(scannerPort))) return 1;
    int n=0;
    for (int i=0;i<air::Slots;++i) n+=member(i);
    return n;
}
// Which part of the channels it takes. See SHARE.
inline int shareOf(int slot) {
    const int n=team();
    if (n<2 || !member(slot)) return 0;
    int before=0;
    for (int i=0;i<slot;++i) before+=member(i);
    return n==2?before+1:before?before+2:1;
}
// Where the target of MODE TRACK is heard: the strongest counts.
inline void tracked(Port port,int rssi) {
    const int me=slotOf(port);
    air::slots[me].track=rssi; air::slots[me].trackAt=millis();
    for (int i=0;i<air::Slots;++i) {
        auto &o=air::slots[i];
        if (i!=me && team()>1 && member(i) && o.trackAt && millis()-o.trackAt<1500 && o.track>rssi) return;
    }
    trackRssi=rssi; trackAt=millis();
}
#endif
inline bool sharing() {
#if defined(HEXDECK_LINK_AIR)
    return team()>1;
#else
    return false;
#endif
}
// Who does the survey, for the screen.
inline const char *who() {
#if defined(HEXDECK_LINK_AIR)
    if (sharing()) return team()>2?"3 scanners":"2 scanners";
#endif
    return scanner;
}
// Ends the survey once every part is in, or one is missing for good.
inline void settle() {
    bool failed=false;
    for (auto &p:parts) if (p.in) { if (!p.done && !p.failed) return; failed|=p.failed; }
    state=failed?State::Failed:State::Done;
}
inline bool helping() { return !pretend && helperAt && millis()-helperAt<4000; }
inline void handle(char *s,Port port) {
    if (pretend) return;
    if (*s=='$') {
        if (arsenal::nmea(live::gps,s,millis()) && port==Port::Uart) uartHeardAt=millis();
        return;
    }
    if (strncmp(s,"HXS1 ",5)) return;
    s+=5;
    if (port==Port::Uart) uartHeardAt=millis();
#if defined(HEXDECK_SLOT_A)
    if (port==Port::Slot) slot::answered();
#endif
    if (!strncmp(s,"RADIO ",6)) {               // RADIO <board> <version> [zigbee] [far]
        const char *name=s+6, *space=strchr(name,' ');
        int n=space?space-name:strlen(name);
        snprintf(helper,sizeof(helper),"%.*s",n,name);
        helperMesh=strstr(name," zigbee")!=nullptr;
        helperFar=strstr(name," far")!=nullptr;
        helperAt=millis(); helperPort=port;
        return;
    }
    if (helping() && port==helperPort) { parseLive(s); return; }
    if (!strncmp(s,"HELLO ",6)) {
        char *name=s+6, *space=strchr(name,' ');
        int n=space?space-name:strlen(name);
#if defined(HEXDECK_LINK_AIR)
        if (wireless(port)) {
            const int me=slotOf(port);
            auto &a=air::slots[me];
            snprintf(a.board,sizeof(a.board),"%.*s",n,name);
            a.heardAt=millis();
            const char *const words[]={" modes"," names"," cams"," wave"," fpv"," share"," room"};
            for (int i=0;i<7;++i) a.can[i]=strstr(name,words[i])!=nullptr;
            if (wiredAt && millis()-wiredAt<4000) return;
            // The first of them leads until it is gone.
            if (scannerPort!=port && wireless(scannerPort) && near(slotOf(scannerPort))) return;
            if (state==State::Waiting && scannerPort!=port) return;
            lead(me);
            return;
        }
#endif
        if (!wireless(port)) wiredAt=millis();
        else if (wiredAt && millis()-wiredAt<4000) return;
        snprintf(scanner,sizeof(scanner),"%.*s",n,name);
        heardAt=millis();
        modes=strstr(name," modes")!=nullptr;
        names=strstr(name," names")!=nullptr;
        cams=strstr(name," cams")!=nullptr;
        room=strstr(name," room")!=nullptr;
        wave=strstr(name," wave")!=nullptr;
        fpv=strstr(name," fpv")!=nullptr;
        split=false;
        if (state!=State::Waiting) scannerPort=port;
        return;
    }
    if (!strncmp(s,"GPS ",4)) { arsenal::nmea(live::gps,s+4,millis()); return; }
    if (state!=State::Waiting) {
#if defined(HEXDECK_LINK_AIR)
        if (wireless(port) && (port==scannerPort || (sharing() && member(slotOf(port))))) {
            if (!strncmp(s,"TRK ",4)) tracked(port,atoi(s+4)); else parseLive(s,port!=scannerPort);
            return;
        }
#endif
        if (port==scannerPort) parseLive(s);
        return;
    }
    Part *part=nullptr;
    for (auto &p:parts) if (p.in && p.port==port) part=&p;
    if (!part) return;
    newsAt=millis();
    if (!strncmp(s,"STEP ",5)) {                // STEP <channels done> <of>
        sscanf(s+5,"%d %d",&part->step,&part->all);
        channelNow=channelsAll=0;
        for (auto &p:parts) if (p.in) { channelNow+=p.done?p.all:p.step; channelsAll+=p.all; }
    }
    else if (!strncmp(s,"BEGIN ",6)) { if (strtoul(s+6,nullptr,10)==seq && !both()) resultCount=0; }
    else if (!strncmp(s,"AP ",3)) parseAp(s+3);
    else if (!strncmp(s,"END ",4)) { if (strtoul(s+4,nullptr,10)==seq) { part->done=true; settle(); } }
    else if (!strncmp(s,"FAIL ",5)) { if (strtoul(s+5,nullptr,10)==seq) { trouble=both()?"One scanner heard nothing.":"The scanner heard nothing."; if (!both()) resultCount=0; part->failed=true; settle(); } }
}
inline void feed(Line &line,int c,Port port) {
    if (c=='\r') return;
    if (c=='\n') { line.text[line.length]=0; handle(line.text,port); line.length=0; }
    else if (line.length<(int)sizeof(line.text)-1) line.text[line.length++]=c;
    else line.length=0;
}

// The Bluetooth link broke: its scanner is gone at once, not after a while.
inline void lost(Port port) {
    const bool led=scannerPort==port;
    if (led) heardAt=0;
#if defined(HEXDECK_LINK_AIR)
    if (wireless(port)) {
        air::slots[slotOf(port)].heardAt=0;
        for (int i=0;led && i<air::Slots;++i) if (near(i)) { lead(i); break; }     // the others go on without it
    }
#endif
    if (state!=State::Waiting) return;
    for (auto &p:parts) if (p.in && p.port==port && !p.done) { trouble="The scanner link broke."; p.failed=true; settle(); }
}

inline void begin() {
#if defined(HEXDECK_LINK_POWER)
    HEXDECK_LINK_POWER;
#endif
#if defined(HEXDECK_LINK_A)
    uart::start();
#endif
#if defined(HEXDECK_SLOT_A)
    slot::start();
#endif
#if defined(HEXDECK_LINK_USB)
    usb::begin();
#endif
}
inline void transmit(const char *line,Port port) {
    if (pretend) return;
#if defined(HEXDECK_LINK_USB)
    if (port==Port::Usb) usb::write(line);
#endif
#if defined(HEXDECK_SLOT_A)
    if (port==Port::Slot) Serial2.print(line);
#endif
#if defined(HEXDECK_LINK_A)
    if (port==Port::Uart) Serial1.print(line);
#endif
#if defined(HEXDECK_LINK_AIR)
    if (wireless(port) && air::send) air::send(slotOf(port),line);
#endif
    (void)line; (void)port;
}
// ---- listening modes ----
inline char mode[48]="";             // empty: plain scanning
inline uint32_t modeAt=0;
// Tells the scanners who takes what, just before every request: SHARE 1 is
// 2.4 GHz, 2 is 5 GHz, 3 and 4 the lower and upper half of 5 GHz, 0 all of it.
// A scanner forgets its share when it is not repeated.
inline bool share() {
    const bool two=sharing();
#if defined(HEXDECK_LINK_AIR)
    if (wireless(scannerPort) && split) for (int i=0;i<air::Slots;++i) {
        if (two?!member(i):airPort(i)!=scannerPort) continue;
        char line[20]; snprintf(line,sizeof(line),"HXS1 SHARE %d\n",shareOf(i));
        transmit(line,airPort(i));
    }
#endif
    return two;
}
inline void repeatMode() {
    char line[64];
    snprintf(line,sizeof(line),"HXS1 MODE %s\n",mode[0]?mode:"SCAN");
    [[maybe_unused]] const bool two=share();
    transmit(line,scannerPort);
#if defined(HEXDECK_LINK_AIR)
    // One is enough for the spectrum and the video search. The others survey meanwhile.
    for (int i=0;two && i<air::Slots;++i) if (member(i) && airPort(i)!=scannerPort)
        transmit(!strncmp(mode,"WAVE",4) || !strcmp(mode,"FPV")?"HXS1 MODE SCAN\n":line,airPort(i));
#endif
    modeAt=millis();
}
// The same for a radio module. What it can do: ZIGBEE and RIDL.
inline char assist[16]="";
inline uint32_t assistAt=0;
inline void repeatAssist() {
    char line[40];
    snprintf(line,sizeof(line),"HXS1 ASSIST %s\n",assist[0]?assist:"OFF");
    transmit(line,helperPort);
    assistAt=millis();
}
inline void setAssist(const char *name) {
    if (!strcmp(assist,name)) return;
    snprintf(assist,sizeof(assist),"%s",name);
    repeatAssist();
}
inline void setMode(const char *name) {
    if (!strcmp(mode,name)) return;
    snprintf(mode,sizeof(mode),"%s",name);
    meshes.clear(); sweeps.clear(); videos.clear();
    trackAt=0; waveFault=0;
    repeatMode();
}
// Call often: reads the transports and, until a scanner is heard, swaps UART pins.
inline void service() {
#if defined(HEXDECK_LINK_A)
    for (int n=0;n<512 && Serial1.available();++n) feed(uartLine,Serial1.read(),Port::Uart);
    if (millis()-uartHeardAt>6000 && millis()-uart::tried>2600) uart::next();
#endif
#if defined(HEXDECK_SLOT_A)
    for (int n=0;n<512 && Serial2.available();++n) feed(slotLine,Serial2.read(),Port::Slot);
    if (slot::heard && millis()-slot::heardAt>6000) { slot::heard=false; slot::start(); }
    else if (!slot::heard && millis()-slot::tried>2600) { slot::swapped=!slot::swapped; slot::start(); }
#endif
#if defined(HEXDECK_LINK_USB)
    for (int n=0,c;n<2048 && (c=usb::read())>=0;++n) feed(usbLine,c,Port::Usb);
#endif
#if defined(HEXDECK_LINK_AIR)
    for (int i=0;i<air::Slots;++i)
        for (int n=0,c;n<4096 && (c=air::slots[i].read())>=0;++n) feed(air::slots[i].line,c,airPort(i));
    // Between requests too, so that the surveys they make by themselves are shared already.
    if (sharing() && !mode[0] && state!=State::Waiting && millis()-modeAt>3000) { share(); modeAt=millis(); }
#endif
    // The scanner goes back to scanning by itself when these stop.
    if (mode[0] && millis()-modeAt>3000) repeatMode();
    if (assist[0] && millis()-assistAt>3000) repeatAssist();
}
// Over Bluetooth the lines can bunch up while the scanner's radio is on Wi-Fi.
inline bool present() { return pretend || (heardAt && millis()-heardAt<(wireless(scannerPort)?12000u:4000u)); }
inline bool canListen() { return pretend || (present() && modes); }
inline bool canName() { return pretend || (present() && names); }
inline bool canCheck() { return pretend || (present() && room); }
inline bool canSpot() { return pretend || (present() && cams); }
inline bool canWave() { return pretend || (present() && wave); }
inline bool canFpv() { return pretend || (present() && fpv); }
inline bool canFar() { return canSpot() && !wireless(scannerPort); }    // MODE RIDL
inline bool helpMesh() { return helping() && helperMesh; }
inline bool helpFar() { return helping() && helperFar; }
inline bool canMesh() { return helpMesh() || canListen(); }
inline bool active() { return state!=State::Idle; }
inline bool start(const char *host) {
    if (!present()) return false;
    char line[64];
    snprintf(line,sizeof(line),"HXS1 SCAN %lu %s\n",(unsigned long)++seq,host);
    resultCount=0;
    mode[0]=0;                       // a scan request also ends any mode
    for (auto &p:parts) p={};
    parts[0]={scannerPort,true,false,false,0,0};
    [[maybe_unused]] const bool two=share();
    transmit(line,scannerPort);
#if defined(HEXDECK_LINK_AIR)
    for (int i=0,n=1;two && i<air::Slots;++i) if (member(i) && airPort(i)!=scannerPort) {
        parts[n++]={airPort(i),true,false,false,0,0};
        transmit(line,airPort(i));
    }
#endif
    state=State::Waiting;
    startedAt=newsAt=millis(); channelNow=channelsAll=0; trouble="";
    return true;
}
// WiFi.scanComplete() style: WIFI_SCAN_RUNNING (-1) while waiting, the network
// count when done, WIFI_SCAN_FAILED (-2) on failure or after 20 seconds without
// news, 30 over Bluetooth. resultCount then tells what had come in by then.
inline int poll() {
    service();
    if (state==State::Done) return resultCount;
    if (state==State::Waiting && (millis()-newsAt>(wireless(scannerPort)?30000u:20000u) || millis()-startedAt>120000)) {
        trouble="No answer from the scanner."; state=State::Failed;
    }
    if (state==State::Failed) return -2;
    return -1;
}
inline void release() { state=State::Idle; }
}
