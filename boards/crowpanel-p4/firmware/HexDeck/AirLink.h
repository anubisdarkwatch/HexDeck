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
// complete, D before the scanner answered anything, K after its first answer,
// E no news about the connection, F no answer in time (code 0) or not enough
// (1), G no scanner service, H a complete link broke. The code is NimBLE's
// reason; the time is how long the connection had lasted.
inline std::atomic<bool> answered{false};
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
inline int found(uint16_t conn,const ble_gatt_error *error,const ble_gatt_chr *chr,void *) {
    if (conn!=handle) return 0;
    if (error->status==BLE_HS_ENOTCONN) return 0;        // broken: the disconnect event follows and says why
    answered=true;
    if (error->status==0 && chr) { lines=chr->val_handle; return 0; }
    if (lines) { heardAt=millis(); go(Step::Up); }
    else { failed('G',error->status); hungUp=true; ble_gap_terminate(conn,BLE_ERR_REM_USER_CONN_TERM); }      // not a scanner after all
    return 0;
}
inline int look(uint16_t conn) {
    ble_uuid128_t id{};
    id.u.type=BLE_UUID_TYPE_128;
    memcpy(id.value,air::Lines,16);
    return ble_gattc_disc_chrs_by_uuid(conn,1,0xFFFF,&id.u,found,nullptr);
}
inline int sized(uint16_t conn,const ble_gatt_error *error,uint16_t,void *) {
    if (error->status==BLE_HS_ENOTCONN) return 0;
    if (!error->status) answered=true;
    if (conn==handle && look(conn)) ble_gap_terminate(conn,BLE_ERR_REM_USER_CONN_TERM);
    return 0;
}
inline int event(ble_gap_event *e,void *) {
    switch (e->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (e->connect.status) { failed('B',e->connect.status); go(Step::Idle); break; }
        handle=e->connect.conn_handle; lines=0; answered=false;
        go(Step::Finding);
        // Longer lines first; every other try does without.
        if ((air::tries%2==0 || ble_gattc_exchange_mtu(handle,sized,nullptr)) && look(handle)) ble_gap_terminate(handle,BLE_ERR_REM_USER_CONN_TERM);
        break;
    case BLE_GAP_EVENT_DISCONNECT:
        // A connection can break before it was ever reported.
        if (step!=Step::Connecting && e->disconnect.conn.conn_handle!=handle) break;
        if (!hungUp) failed(step==Step::Connecting?'C':step==Step::Up?'H':answered?'K':'D',e->disconnect.reason);
        hungUp=false;
        handle=BLE_HS_CONN_HANDLE_NONE; lines=0; broke=true;
        go(Step::Idle);
        break;
    case BLE_GAP_EVENT_NOTIFY_RX:
        if (e->notify_rx.conn_handle!=handle) break;
        for (os_mbuf *m=e->notify_rx.om;m;m=SLIST_NEXT(m,om_next)) air::received(m->om_data,m->om_len);
        heardAt=millis();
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
// Call from loop(). free: no survey, download or network login is using the radio.
inline void tick(uint32_t now,bool free,const char *name) {
    if (broke.exchange(false)) {
        dualband::airLine.length=0;
        dualband::lost(dualband::Port::Air);
        retryAt=now+200;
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
            if (!greetedAt) ble_gap_set_data_len(handle,251,2120);     // longer packets, if both radios have them
            greetedAt=now?now:1;
        }
        break;
    case Step::Finding:
        if (int32_t(now-since)>8000) { failed('F',answered); hungUp=true; hangUp(); since=now; }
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
