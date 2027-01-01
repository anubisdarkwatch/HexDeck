#pragma once
// The C5's Bluetooth for AirLink.h, which is the firmware's own file: one stack,
// started at boot. Adverts for the browser wait in a queue until loop() sends them.
#include <Arduino.h>
#include <BLEDevice.h>
#include <host/ble_gap.h>
#include <atomic>
#include "Live.h"
namespace radio {
enum class State { Cold, Starting, Ready, Failed };
struct Stack { std::atomic<State> status{State::Cold}; };
inline Stack bt;
inline void begin(Stack &s) {
    if (s.status!=State::Cold) return;
    s.status=BLEDevice::init("")?State::Ready:State::Failed;
}
}
namespace ble {
struct Heard { uint8_t mac[6], flags; int8_t rssi; uint8_t length, payload[31]; };
inline live::Queue<Heard,64> adverts;
inline void (*makeWay)()=nullptr;
inline bool listening=false;
inline int hear(ble_gap_event *event,void *) {
    if (event->type!=BLE_GAP_EVENT_DISC) return 0;
    auto &r=event->disc;
    Heard h{};
    for (int i=0;i<6;++i) h.mac[i]=r.addr.val[5-i];
    h.flags=(r.addr.type&1)|(r.event_type==BLE_HCI_ADV_RPT_EVTYPE_ADV_IND || r.event_type==BLE_HCI_ADV_RPT_EVTYPE_DIR_IND?2:0);
    h.rssi=r.rssi;
    h.length=std::min<size_t>(r.length_data,sizeof(h.payload));
    if (h.length) memcpy(h.payload,r.data,h.length);
    adverts.put(h);
    return 0;
}
// Listens a third of the time: the browser's Wi-Fi needs the same radio. Its
// beacon goes out every 102.4 ms, so listening every 100 ms would cover it for
// seconds on end, and phones leave a network they no longer hear.
inline bool listen() {
    if (listening) return true;
    if (radio::bt.status!=radio::State::Ready || !ble_hs_synced()) return false;
    if (makeWay) makeWay();
    uint8_t type=0;
    if (ble_hs_id_infer_auto(0,&type)) return false;
    ble_gap_disc_params p{};
    p.passive=1; p.itvl=HEXDECK_LOOK_EVERY; p.window=HEXDECK_LOOK_EVERY/3;
    adverts.clear();
    listening=ble_gap_disc(type,BLE_HS_FOREVER,&p,hear,nullptr)==0;
    return listening;
}
inline void unlisten() { if (listening) { ble_gap_disc_cancel(); listening=false; } }
}
