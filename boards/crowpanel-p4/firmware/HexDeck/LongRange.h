#pragma once
// Drone Remote ID over Bluetooth 5, long range (coded PHY) included. Listens only.
//
// The Bluetooth libraries that come with the Arduino core leave extended
// scanning out, but the radio controller in the ESP32-S3, C5 and H2 has it.
// So while a drone tool listens, this file runs the controller itself with
// standard HCI commands. The usual library must be shut down first and is
// started again afterwards. If any step fails, start() returns false and stays
// that way, and the caller goes back to ordinary Bluetooth 4 listening.
#include "Live.h"
#if defined(ARDUINO) && (CONFIG_IDF_TARGET_ESP32S3 || CONFIG_IDF_TARGET_ESP32C5 || CONFIG_IDF_TARGET_ESP32H2)
#include <Arduino.h>
#include <esp32-hal-bt.h>
#include <esp32-hal-alloc-ble-mem.h>
#include <esp_bt.h>
#if !CONFIG_IDF_TARGET_ESP32S3
#include <esp_hci_transport.h>
#include <esp_hci_internal.h>
#endif

namespace longrange {
constexpr bool Native=true;
inline bool running=false, listening=false, failed=false;
inline volatile int answered=-1;               // the command the controller last replied to
inline volatile uint8_t result=0;
inline arsenal::Joiner joiner;

// An event from the controller, starting at its event code. Runs on its task.
inline void event(const uint8_t *e,int n) {
    if (n>=6 && e[0]==0x0E) { result=e[5]; answered=arsenal::le16(e+3); return; }    // command complete
    if (n>=6 && e[0]==0x0F) { result=e[2]; answered=arsenal::le16(e+4); return; }    // command status
    arsenal::extended(e,n,[](const arsenal::Extended &x) {
        joiner.add(x,[&](const uint8_t *data,int size) {
            live::Rid r{};
            memcpy(r.mac,x.mac,6); r.rssi=x.rssi;
            r.link=x.legacy?live::Bluetooth:live::LongRange;
            arsenal::bleRemoteIds(data,size,[&](const uint8_t *m) { memcpy(r.message,m,sizeof(r.message)); live::rids.put(r); });
        });
    });
}
#if !CONFIG_IDF_TARGET_ESP32S3
inline int receive(hci_trans_pkt_ind_t type,uint8_t *data,uint16_t) {
    if (type!=HCI_EVT_IND) return -1;        // there are no connections, so nothing else comes
    event(data,2+data[1]);
    r_ble_hci_trans_buf_free(data);            // the receiver owns the buffer
    return 0;
}
inline bool attach() { return hci_transport_host_callback_register(receive)==0; }
inline bool send(const uint8_t *command,int n) {
    uint8_t *buffer=r_ble_hci_trans_buf_alloc(ESP_HCI_INTERNAL_BUF_CMD);
    if (!buffer) return false;
    memcpy(buffer,command,n);
    return hci_transport_host_cmd_tx(buffer,0)==0;
}
#else
inline void ready() {}
inline int receive(uint8_t *data,uint16_t n) {
    if (n>1 && data[0]==4) event(data+1,n-1);  // 4: an event packet
    return 0;
}
inline bool attach() {
    static const esp_vhci_host_callback_t calls={ready,receive};
    return esp_vhci_host_register_callback(&calls)==ESP_OK;
}
inline bool send(const uint8_t *command,int n) {
    static uint8_t packet[40];
    for (int i=0;!esp_vhci_host_check_send_available();++i) { if (i==50) return false; delay(2); }
    packet[0]=1;                               // 1: a command packet
    memcpy(packet+1,command,n);
    esp_vhci_host_send_packet(packet,n+1);
    return true;
}
#endif
// Sends one command and waits for the controller to accept it.
template<int N> bool command(uint16_t code,const uint8_t (&data)[N],int n=N) {
    uint8_t bytes[3+N]={uint8_t(code),uint8_t(code>>8),uint8_t(n)};
    memcpy(bytes+3,data,n);
    answered=-1;
    if (!send(bytes,3+n)) return false;
    for (uint32_t began=millis();answered!=code;delay(1)) if (millis()-began>600) return false;
    return result==0;
}
inline bool enable(bool on) {
    // On or off, report repeats, no time limit.
    const uint8_t p[]={uint8_t(on),0,0,0,0,0};
    if (!command(0x2042,p)) return false;
    listening=on;
    return true;
}
inline void stop() {
    if (!running) return;
    if (listening) enable(false);
    running=listening=false;
    btStop();
}
// Bluetooth 4 and 5 adverts together, or with codedOnly just the long-range ones.
inline bool start(bool codedOnly) {
    if (running) {
        if (listening || enable(true)) return true;
        failed=true;
        stop();
        return false;
    }
    if (failed) return false;
    joiner.n=0;
    const uint8_t none[1]={0};
    const uint8_t events[8]={0x90,0x80,0x00,0x02,0x00,0x80,0x00,0x20}, reports[8]={0x1F,0x10};
    // Passive, public address, no filter. Times are in 0.625 ms: every 100 ms
    // listen 45 ms on each of the two radio modes, or 90 ms on the coded one.
    const uint8_t both[]={0,0,5, 0,160,0,72,0, 0,160,0,72,0}, coded[]={0,0,4, 0,160,0,144,0};
    running=btStart();
    bool ok=running && attach() &&
            command(0x0C03,none,0) &&          // reset
            command(0x0C01,events) &&          // which events to send
            command(0x2001,reports) &&         // extended advert reports among them
            (codedOnly?command(0x2041,coded):command(0x2041,both)) && enable(true);
    if (ok) return true;
    failed=true;
    stop();
    return false;
}
// Keeps the controller up while Wi-Fi has the radio.
inline void pause() { if (listening) enable(false); }
}
#else
namespace longrange {
constexpr bool Native=false, running=false, listening=false, failed=true;
inline void stop() {}
inline void pause() {}
inline bool start(bool) { return false; }
}
#endif
