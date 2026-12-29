#pragma once
// Survey of the 802.15.4 channels 11-26, for Zigbee and Thread. Listens only.
// Used by the C5 scanner and the H2 module; the caller owns the radio meanwhile.
#include <Arduino.h>
#include <esp_ieee802154.h>
#include "Arsenal.h"

namespace mesh154 {
struct Heard { uint8_t size, bytes[24]; int8_t rssi; };
constexpr unsigned Slots=16;
DRAM_ATTR volatile Heard ring[Slots];
DRAM_ATTR volatile unsigned head=0, tail=0;
DRAM_ATTR volatile uint32_t frames=0;
DRAM_ATTR volatile int8_t level=-100;
DRAM_ATTR volatile bool measured=false;
}
// These callbacks run in interrupt context, so they only copy the start of each frame.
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

namespace mesh154 {
uint8_t channel=11, first=11, last=26;     // from first to last: two scanners share them
uint32_t hopAt=0;
bool listening=false;
bool begin() {
    if (esp_ieee802154_enable()!=ESP_OK) return false;
    esp_ieee802154_set_promiscuous(true);
    esp_ieee802154_set_rx_when_idle(true);
    head=tail=0; frames=0; measured=listening=false;
    channel=last; hopAt=0;
    return true;
}
void end() { esp_ieee802154_sleep(); esp_ieee802154_disable(); }
// Calls net(mesh,channel,rssi) for each frame that names a network, and
// energy(channel,frames,dBm) as it leaves each channel, 220 ms apart.
template<class Net,class Energy> void tick(uint32_t now,Net net,Energy energy) {
    if (measured && !listening) { listening=true; esp_ieee802154_receive(); }
    while (tail!=head) {
        uint8_t bytes[24];
        volatile Heard &h=ring[tail%Slots];
        int n=h.size, rssi=h.rssi;
        for (int i=0;i<n;++i) bytes[i]=h.bytes[i];
        tail=tail+1;
        arsenal::Mesh m;
        if (arsenal::mesh(bytes,n,m)) net(m,channel,rssi);
    }
    if (hopAt && now-hopAt<220) return;
    if (hopAt) { uint32_t f=frames; frames=0; energy(channel,f,int(level)); }
    hopAt=now?now:1;
    channel=channel>=last?first:channel+1;
    esp_ieee802154_set_channel(channel);
    measured=listening=false;
    esp_ieee802154_energy_detect(500);           // 8 ms, then listen for frames
}
}
