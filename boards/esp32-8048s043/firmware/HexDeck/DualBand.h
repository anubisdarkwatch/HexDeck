#pragma once
// Link to a HEXDECK C5 scanner (boards/c5-scanner) for dual-band Wi-Fi surveys.
// The scanner is an ESP32-C5 board that hears 2.4 and 5 GHz. It says HELLO
// every second and answers "HXS1 SCAN <seq> <host>" with its next finished scan.
//
// The board header picks the transports:
//   HEXDECK_LINK_A, HEXDECK_LINK_B   UART pins at 115200 baud. The link tries
//                                     both orientations until it hears HELLO,
//                                     so TX and RX may be wired either way.
//   HEXDECK_LINK_FIXED                B can only be an input: A is TX, B is RX.
//   HEXDECK_LINK_USB                  USB host port (ESP32-S3 / P4): talks to
//                                     the C5's USB serial, e.g. a T-Dongle-C5.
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
#if defined(HEXDECK_LINK_USB)
#include <usb/usb_host.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#endif

namespace dualband {
constexpr int Max=128;
constexpr char Bands[]="2.4 + 5 GHz";
struct Result { char name[33], address[18]; int rssi, channel; uint8_t auth; };
inline Result results[Max];
inline int resultCount=0;
inline char scanner[24]="";          // board name from the last HELLO
inline uint32_t heardAt=0;
enum class State { Idle, Waiting, Done, Failed };
inline State state=State::Idle;
inline uint32_t seq=0, startedAt=0;
inline bool fromUsb=false;           // which transport answered last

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
inline bool swapped=false;
inline uint32_t tried=0;
inline void start() {
    Serial1.end();
    int rx=swapped?HEXDECK_LINK_A:HEXDECK_LINK_B, tx=swapped?HEXDECK_LINK_B:HEXDECK_LINK_A;
    Serial1.begin(115200,SERIAL_8N1,rx,tx);
    tried=millis();
}
}
#endif

// ---- protocol ----
struct Line { char text[120]; int length=0; };
inline Line uartLine, usbLine;

inline int hexValue(char c) {
    if (c>='0'&&c<='9') return c-'0';
    if (c>='a'&&c<='f') return c-'a'+10;
    if (c>='A'&&c<='F') return c-'A'+10;
    return -1;
}
// "HXS1 AP <bssid> <channel> <rssi> <auth> <ssid hex or ->"
inline void parseAp(char *s) {
    if (resultCount>=Max) return;
    char *bssid=strtok(s," "), *ch=strtok(nullptr," "), *rssi=strtok(nullptr," "),
         *auth=strtok(nullptr," "), *ssid=strtok(nullptr," ");
    if (!bssid || !ch || !rssi || !auth || !ssid || strlen(bssid)!=17) return;
    Result &r=results[resultCount];
    snprintf(r.address,sizeof(r.address),"%s",bssid);
    for (char *p=r.address;*p;++p) if (*p>='a'&&*p<='f') *p-=32;   // match WiFi.BSSIDstr()
    r.channel=atoi(ch); r.rssi=atoi(rssi); r.auth=atoi(auth);
    int n=0;
    if (strcmp(ssid,"-"))
        for (int i=0;ssid[i]&&ssid[i+1]&&n<32;i+=2) {
            int hi=hexValue(ssid[i]), lo=hexValue(ssid[i+1]);
            if (hi<0||lo<0) break;
            r.name[n++]=char(hi*16+lo);
        }
    r.name[n]=0;
    if (r.channel>0) ++resultCount;
}
inline void handle(char *s,bool usbPort) {
    if (strncmp(s,"HXS1 ",5)) return;
    s+=5;
    if (!strncmp(s,"HELLO ",6)) {
        char *name=s+6, *space=strchr(name,' ');
        int n=space?space-name:strlen(name);
        snprintf(scanner,sizeof(scanner),"%.*s",n,name);
        heardAt=millis();
        if (state!=State::Waiting) fromUsb=usbPort;
        return;
    }
    if (state!=State::Waiting || usbPort!=fromUsb) return;
    if (!strncmp(s,"BEGIN ",6)) { if (strtoul(s+6,nullptr,10)==seq) resultCount=0; }
    else if (!strncmp(s,"AP ",3)) parseAp(s+3);
    else if (!strncmp(s,"END ",4)) { if (strtoul(s+4,nullptr,10)==seq) state=State::Done; }
    else if (!strncmp(s,"FAIL ",5)) { if (strtoul(s+5,nullptr,10)==seq) state=State::Failed; }
}
inline void feed(Line &line,int c,bool usbPort) {
    if (c=='\r') return;
    if (c=='\n') { line.text[line.length]=0; handle(line.text,usbPort); line.length=0; }
    else if (line.length<(int)sizeof(line.text)-1) line.text[line.length++]=c;
    else line.length=0;
}

inline void begin() {
#if defined(HEXDECK_LINK_POWER)
    HEXDECK_LINK_POWER;
#endif
#if defined(HEXDECK_LINK_A)
    uart::start();
#endif
#if defined(HEXDECK_LINK_USB)
    usb::begin();
#endif
}
// Call often: reads the transports and, until a scanner is heard, swaps UART pins.
inline void service() {
#if defined(HEXDECK_LINK_A)
    for (int n=0;n<512 && Serial1.available();++n) feed(uartLine,Serial1.read(),false);
#if !defined(HEXDECK_LINK_FIXED)
    if (millis()-heardAt>5000 && millis()-uart::tried>3000) { uart::swapped=!uart::swapped; uart::start(); }
#endif
#endif
#if defined(HEXDECK_LINK_USB)
    for (int n=0,c;n<2048 && (c=usb::read())>=0;++n) feed(usbLine,c,true);
#endif
}
inline bool present() { return heardAt && millis()-heardAt<4000; }
inline bool active() { return state!=State::Idle; }
inline bool start(const char *host) {
    if (!present()) return false;
    char line[64];
    snprintf(line,sizeof(line),"HXS1 SCAN %lu %s\n",(unsigned long)++seq,host);
    resultCount=0;
#if defined(HEXDECK_LINK_USB)
    if (fromUsb) usb::write(line);
#endif
#if defined(HEXDECK_LINK_A)
    if (!fromUsb) Serial1.print(line);
#endif
    state=State::Waiting;
    startedAt=millis();
    return true;
}
// WiFi.scanComplete() style: WIFI_SCAN_RUNNING (-1) while waiting, the network
// count when done, WIFI_SCAN_FAILED (-2) on failure or after 20 seconds.
inline int poll() {
    service();
    if (state==State::Done) return resultCount;
    if (state==State::Failed || millis()-startedAt>20000) { state=State::Failed; return -2; }
    return -1;
}
inline void release() { state=State::Idle; }
}
