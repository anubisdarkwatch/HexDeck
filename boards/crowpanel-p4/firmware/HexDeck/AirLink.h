#pragma once
// The radio side of the Bluetooth link to a C5 scanner. DualBand.h keeps the
// scanner list, the pairing and the bytes; boards/c5-scanner's Air.h is the
// other end. Included by main.cpp after Radio.h and DualBand.h.
//
// tick() runs on the UI task and moves one step at a time. The callbacks run
// on the Bluetooth task and only record what happened. The BLE tools share
// the radio: a connection may stay up while they listen, but looking for the
// scanner makes way for them.
#include <host/ble_gap.h>
#include <host/ble_gatt.h>
#include <atomic>
#include "Radio.h"
#include "DualBand.h"

namespace airlink {
namespace air=dualband::air;
enum class Step : uint8_t { Idle, Seeking, Connecting, Finding, Up };
inline std::atomic<Step> step{Step::Idle};
inline std::atomic<uint16_t> handle{BLE_HS_CONN_HANDLE_NONE}, lines{0};
inline std::atomic<uint32_t> since{0}, heardAt{0};
inline std::atomic<bool> broke{false}, hungUp{false};     // hungUp: by this side, and already explained
inline air::Scanner target{};
inline uint32_t retryAt=0, greetedAt=0;
// What went wrong last, for the C5 Link screen. Letters: A the call was refused,
// B it ended without a connection, C the connection broke before it was
// complete, D before the scanner said anything, E no news about the
// connection, F the scanner said nothing in time, H a complete link broke. The
// code is NimBLE's reason; the time is how long that step had lasted.
inline std::atomic<bool> padded{false};                  // a long packet came through
inline bool widened=false;
inline void failed(char where,int code) { air::lasted=millis()-since; air::where=where; air::code=code; }

inline void go(Step s) { since=millis(); step=s; }
inline int seen(ble_gap_event *event,void *) {
    if (event->type!=BLE_GAP_EVENT_DISC) return 0;
    auto &r=event->disc;
    air::Seen s{};
    if (!air::advert(r.data,r.length_data,s)) return 0;
    memcpy(s.who.mac,r.addr.val,6); s.who.type=r.addr.type;
    s.rssi=r.rssi; s.at=millis();
    air::heard.put(s);
    return 0;
}
// The scanner speaks first. Its first line tells which characteristic carries
// the lines, so nothing has to be looked up.
inline void words(uint16_t conn,uint16_t from,const os_mbuf *m) {
    if (step==Step::Connecting) handle=conn;             // it was quicker than the connect event
    if (conn!=handle) return;
    if (step!=Step::Up) {
        if (m->om_len<5 || memcmp(m->om_data,"HXS1 ",5)) return;
        lines=from; padded=false;
        heardAt=millis();
        go(Step::Up);
    }
    heardAt=millis();
    if (m->om_len>=9 && !memcmp(m->om_data,"HXS1 PAD ",9)) { padded=true; return; }
    for (;m;m=SLIST_NEXT(m,om_next)) air::received(m->om_data,m->om_len);
}
inline int sized(uint16_t,const ble_gatt_error*,uint16_t,void*) { return 0; }
inline int event(ble_gap_event *e,void *) {
    switch (e->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (e->connect.status) { failed('B',e->connect.status); go(Step::Idle); break; }
        if (step!=Step::Connecting) break;             // it has already spoken
        handle=e->connect.conn_handle;
        go(Step::Finding);
        break;
    case BLE_GAP_EVENT_DISCONNECT:
        // A connection can break before it was ever reported.
        if (step!=Step::Connecting && e->disconnect.conn.conn_handle!=handle) break;
        if (!hungUp) failed(step==Step::Connecting?'C':step==Step::Up?'H':'D',e->disconnect.reason);
        hungUp=false;
        handle=BLE_HS_CONN_HANDLE_NONE; lines=0; broke=true;
        go(Step::Idle);
        break;
    case BLE_GAP_EVENT_NOTIFY_RX:
        if (e->notify_rx.om) words(e->notify_rx.conn_handle,e->notify_rx.attr_handle,e->notify_rx.om);
        break;
    default: break;
    }
    return 0;
}
inline void send(const char *line) {
    if (step!=Step::Up) return;
    const uint16_t conn=handle, to=lines;
    const int room=std::max(20,int(ble_att_mtu(conn))-3);
    for (int n=strlen(line);n>0;line+=room,n-=room)
        if (ble_gattc_write_no_rsp_flat(conn,to,line,std::min(n,room))) return;
}
// Stops looking for the scanner, because a Bluetooth tool wants to listen.
inline void yield() {
    if (step==Step::Seeking) { ble_gap_disc_cancel(); go(Step::Idle); }
    else if (step==Step::Connecting) {
        ble_gap_conn_cancel();
        for (int i=0;i<40 && step==Step::Connecting;++i) delay(10);
    }
    retryAt=millis()+3000;
}
inline void begin() { air::send=send; ble::makeWay=yield; }
inline void hangUp() {
    if (step==Step::Connecting) ble_gap_conn_cancel();
    else if (handle!=BLE_HS_CONN_HANDLE_NONE) ble_gap_terminate(handle,BLE_ERR_REM_USER_CONN_TERM);
}
// Drops the link so that Wi-Fi has the radio to itself. tick() brings it back.
inline void pause() {
    if (step==Step::Up || step==Step::Finding) {
        hungUp=true; hangUp();
        for (int i=0;i<80 && step!=Step::Idle;++i) delay(10);
    } else yield();
    retryAt=millis()+3000;
}
// Call from loop(). free: no survey, download or network login is using the radio.
inline void tick(uint32_t now,bool free,const char *name) {
    if (broke.exchange(false)) {
        dualband::airLine.length=0;
        dualband::lost(dualband::Port::Air);
        if (int32_t(retryAt-now)<200) retryAt=now+200;     // unless it was put off on purpose
    }
    const Step at=step;
    const bool other=air::paired && memcmp(&target,&air::mine,sizeof(target));   // paired anew meanwhile
    air::link=at==Step::Up && !other?air::Link::Up:air::paired?air::Link::Trying:air::Link::Off;
    const bool wanted=!dualband::pretend && (air::paired || air::looking);
    if (!wanted && at==Step::Idle) return;
    if (radio::bt.status!=radio::State::Ready || !ble_hs_synced()) {
        if (wanted && (free || air::looking) && now>2500) radio::begin(radio::bt);
        return;
    }
    switch (at) {
    case Step::Up:
        if (!air::paired || other || int32_t(now-heardAt)>15000) { hangUp(); heardAt=now; break; }
        if (!greetedAt || now-greetedAt>5000) {
            char line[48];
            snprintf(line,sizeof(line),"HXS1 HI %s\n",name);
            send(line);
            // Longer packets make a survey quicker, but the link works without:
            // the scanner sends a long one first, and every other try does without.
            if (!greetedAt) {
                widened=false;
                if (air::tries%2) { ble_gap_set_data_len(handle,251,2120); ble_gattc_exchange_mtu(handle,sized,nullptr); }
            }
            greetedAt=now?now:1;
        }
        if (padded && !widened) { widened=true; send("HXS1 WIDE\n"); }
        break;
    case Step::Finding:
        if (int32_t(now-since)>10000) { failed('F',0); hungUp=true; hangUp(); since=now; }
        break;
    case Step::Connecting:
        if (!air::paired || other || int32_t(now-since)>12000) { hangUp(); if (int32_t(now-since)>14000) { failed('E',0); go(Step::Idle); } }
        break;
    case Step::Seeking:
        if (!air::looking || air::paired) { ble_gap_disc_cancel(); go(Step::Idle); }
        break;
    case Step::Idle: {
        greetedAt=0;
        if (int32_t(now-retryAt)<0 || ble::listening || ble_gap_disc_active() || ble_gap_conn_active()) break;
        uint8_t own=0;
        if (ble_hs_id_infer_auto(0,&own)) break;
        if (!air::paired) {                      // the pairing screen: list who is near
            ble_gap_disc_params p{};
            p.passive=1; p.itvl=160; p.window=120;
            go(Step::Seeking);
            if (ble_gap_disc(own,BLE_HS_FOREVER,&p,seen,nullptr)) { go(Step::Idle); retryAt=now+1000; }
            break;
        }
        if (!free && !air::looking) break;
        target=air::mine;
        ble_addr_t to{};
        to.type=target.type; memcpy(to.val,target.mac,6);
        ble_gap_conn_params p{};
        p.scan_itvl=160; p.scan_window=air::looking?120:56;      // a third of the time, so Wi-Fi keeps working
        p.itvl_min=24; p.itvl_max=40;            // 30 to 50 ms
        p.supervision_timeout=800;               // 8 s: the scanner's radio is often on Wi-Fi
        hungUp=false;
        go(Step::Connecting);
        retryAt=now+(air::looking?200:14000);    // tries 10 s, which spans a survey, then rests
        air::tries=air::tries+1;
        if (int rc=ble_gap_connect(own,&to,10000,&p,event,nullptr)) { failed('A',rc); go(Step::Idle); retryAt=now+1000; }
        break; }
    }
}
}
