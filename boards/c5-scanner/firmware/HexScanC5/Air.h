#pragma once
// The wireless port: a Bluetooth LE link that carries the same lines as the
// UART and USB ports, so a scanner on any USB charger can serve a HEXDECK.
//
// One GATT service with one characteristic. The HEXDECK writes its lines to it
// and the scanner sends its own as notifications. The scanner takes one
// HEXDECK at a time and drops a connection that stays silent, so a stray phone
// cannot keep it busy. Nothing private crosses the link: it carries what
// anyone nearby can hear on the air.
//
// The scanner speaks first: its HELLO tells the HEXDECK which characteristic
// to write to. No lookup and no pairing keys are needed.
//
// The C5 has a single radio, and a Bluetooth connection fails unless both
// sides meet several times within its first quarter second. So Wi-Fi makes way:
// every few seconds there is a window in which the scanner can be found, and after a HEXDECK connects Wi-Fi waits until it has said HI. While
// a HEXDECK is served over a wire there are no windows.
#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <host/ble_gap.h>
#include <host/ble_gatt.h>
#include <atomic>
#include "Scan.h"
#include "Capture.h"
#include "Board.h"

namespace air {
constexpr char Service[]="2ca12ebf-79fb-4129-b7af-2736d84db766";     // HEXDECK scanner link
constexpr char Lines[]  ="2ca12ec0-79fb-4129-b7af-2736d84db766";
constexpr uint32_t Window=2000;        // ms on the air, every few seconds of surveying
constexpr uint32_t Patience=12000;     // for a new link to be completed
constexpr uint32_t Silence=20000;      // a HEXDECK greets every 5 seconds
#if defined(HEXSCAN_XIAO)
constexpr char ShortName[]="XIAO C5";
#elif defined(HEXSCAN_DEVKIT)
constexpr char ShortName[]="DevKit";
#else
constexpr char ShortName[]="T-Dongle";
#endif

constexpr uint16_t None=0xFFFF;
std::atomic<uint16_t> peer{None};
std::atomic<uint32_t> heardAt{0};
std::atomic<bool> fresh{false};        // a new connection: forget the old one's bytes
std::atomic<uint32_t> joinedAt{0};
std::atomic<bool> greeted{false};      // it has said something, so the link is complete
std::atomic<uint32_t> greetedAt{0};
std::atomic<bool> wide{false};         // long packets reach it
int pads=0; uint32_t padAt=0;
uint32_t windowAt=0;                   // 0: no window open
uint32_t sendingAt=0;                  // since when a survey is on its way
bool open=false;                       // and the advert is out
bool up=false;
BLECharacteristic *lines=nullptr;

// One side writes and the other reads, each on its own task.
template<uint32_t N> struct Ring {
    uint8_t data[N];
    std::atomic<uint32_t> head{0}, tail{0};
    uint32_t used() const { return head-tail; }
    bool put(const uint8_t *p,size_t n) {          // all of it or nothing: lines stay whole
        uint32_t h=head;
        if (n>N-(h-tail)) return false;
        for (size_t i=0;i<n;++i) data[(h+i)%N]=p[i];
        head=h+n;
        return true;
    }
    size_t peek(uint8_t *p,size_t n) const {
        uint32_t t=tail, have=head-t;
        if (n>have) n=have;
        for (size_t i=0;i<n;++i) p[i]=data[(t+i)%N];
        return n;
    }
    void clear() { tail=head.load(); }
};
Ring<512> in;
Ring<16384> out;                       // a survey of 128 networks fits

struct Link : Stream {
    size_t write(uint8_t c) override { return write(&c,1); }
    size_t write(const uint8_t *p,size_t n) override { return peer!=None && out.put(p,n)?n:0; }
    int available() override { return in.used(); }
    int read() override { uint8_t c; if (!in.peek(&c,1)) return -1; ++in.tail; return c; }
    int peek() override { uint8_t c; return in.peek(&c,1)?c:-1; }
} link;

// Remembers why the last connection ended, for the screen.
int ended(ble_gap_event *e,void*) {
    if (e->type==BLE_GAP_EVENT_CONNECT) ++state.joins;
    if (e->type==BLE_GAP_EVENT_DISCONNECT) state.ended=e->disconnect.reason;
    return 0;
}
ble_gap_event_listener listener;
void join(uint16_t handle) {
    if (peer==handle) return;
    heardAt=joinedAt=millis(); greeted=false; wide=false; fresh=true; peer=handle;
}
struct OnServer : BLEServerCallbacks {
    void onConnect(BLEServer*,ble_gap_conn_desc *desc) override { join(desc->conn_handle); }
    void onDisconnect(BLEServer*,ble_gap_conn_desc *desc) override { if (peer==desc->conn_handle) peer=None; }
} onServer;
struct OnLines : BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *c,ble_gap_conn_desc*) override {
        String v=c->getValue();
        in.put(reinterpret_cast<const uint8_t*>(v.c_str()),v.length());
        heardAt=millis();
        if (!greeted) { greetedAt=millis(); greeted=true; }
    }
} onLines;

bool linked() { return peer!=None; }

void start() {
    if (up) return;
    capture::Fence fence;
    if (!BLEDevice::init(ShortName)) return;
    BLEServer *server=BLEDevice::createServer();
    ble_gap_event_listener_unregister(&listener);
    ble_gap_event_listener_register(&listener,ended,nullptr);
    server->setCallbacks(&onServer);
    server->advertiseOnDisconnect(false);          // hold() decides
    BLEService *service=server->createService(Service);
    lines=service->createCharacteristic(Lines,BLECharacteristic::PROPERTY_WRITE|BLECharacteristic::PROPERTY_WRITE_NR|BLECharacteristic::PROPERTY_NOTIFY);
    lines->setCallbacks(&onLines);
    service->start();
    BLEAdvertisementData advert;
    advert.setFlags(0x06);
    advert.setCompleteServices(BLEUUID(Service));
    advert.setShortName(ShortName);
    BLEAdvertising *a=BLEDevice::getAdvertising();
    a->setAdvertisementData(advert);
    a->setMinInterval(48); a->setMaxInterval(64);    // 30 to 40 ms: the windows are short
    up=true;
}
// Long-range Bluetooth needs the radio controller to itself.
void stop() {
    if (!up) return;
    if (peer!=None) { ble_gap_terminate(peer,0x13); delay(120); }
    peer=None; lines=nullptr; up=false; windowAt=0; open=false;
    BLEDevice::deinit(false);
}

// Asked between two channels: should Wi-Fi keep waiting? The first question
// opens a window. busy: a HEXDECK on a wire is being served.
bool hold(uint32_t now,bool busy) {
    if (!up) return false;
    if (peer!=None) {
        if (open && ble_gap_adv_active()) BLEDevice::getAdvertising()->stop();
        windowAt=0; open=false;
        // Results first: a new survey would take the radio from them.
        if (greeted && out.used()>300) {
            if (!sendingAt) sendingAt=now?now:1;
            if (int32_t(now-sendingAt)<int32_t(Patience)) return true;
        } else sendingAt=0;
        // The connection may be younger than now, which was read before it.
        return greeted?int32_t(now-greetedAt)<1500:int32_t(now-joinedAt)<int32_t(Patience);
    }
    if (busy && !windowAt) return false;
    if (!windowAt) { windowAt=now?now:1; open=false; }
    if (now-windowAt<Window) {
        if (!open) open=BLEDevice::getAdvertising()->start();
        return true;
    }
    if (ble_gap_adv_active()) BLEDevice::getAdvertising()->stop();
    if (now-windowAt<Window+400) return true;      // someone may have connected just now
    windowAt=0; open=false;
    return false;
}
// Call from loop().
void tick(uint32_t now) {
    if (!up) return;
    // The stack reports a connection only after some more talk between the two
    // radios. Look for it, so that Wi-Fi does not cut in on that; and look
    // whether it is still there.
    ble_gap_conn_desc desc;
    if (peer==None) {
        for (uint16_t h=0;h<8;++h) if (!ble_gap_conn_find(h,&desc) && desc.role==BLE_GAP_ROLE_SLAVE) { join(h); break; }
    } else if (ble_gap_conn_find(peer,&desc)) peer=None;
    if (fresh.exchange(false)) { in.clear(); out.clear(); pads=0; padAt=now; }
    const uint16_t to=peer;
    if (to==None) { state.joining=false; return; }
    state.joining=!greeted;
    if (int32_t(now-heardAt)>int32_t(Silence)) { ble_gap_terminate(to,0x13); heardAt=now; return; }
    // Send what fits in the Bluetooth stack's buffers; the rest waits its turn.
    // Packets are short until a long one is known to get through.
    uint8_t part[244];
    const int most=std::min<int>(sizeof(part),int(ble_att_mtu(to))-3), room=wide?most:std::min(most,20);
    if (greeted && !wide && most>100 && pads<3 && !out.used() && int32_t(now-padAt)>400) {
        ++pads; padAt=now;
        memset(part,'.',most); memcpy(part,"HXS1 PAD ",9); part[most-1]='\n';
        if (os_mbuf *m=ble_hs_mbuf_from_flat(part,most)) ble_gatts_notify_custom(to,lines->getHandle(),m);
    }
    for (int k=0;k<12 && room>=20 && out.used() && os_msys_num_free()>10;++k) {
        size_t n=out.peek(part,room);
        os_mbuf *m=ble_hs_mbuf_from_flat(part,n);
        if (!m || ble_gatts_notify_custom(to,lines->getHandle(),m)) break;
        out.tail+=n;
    }
}
}
