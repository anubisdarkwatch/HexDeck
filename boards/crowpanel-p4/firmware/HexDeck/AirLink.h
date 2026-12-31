#pragma once
// The radio side of the Bluetooth links to C5 scanners, three at most.
// DualBand.h keeps the scanner list, the pairing and the bytes, and shares the
// work out; boards/c5-scanner's Air.h is the other end. Included by main.cpp
// after Radio.h and DualBand.h.
//
// tick() runs on the UI task and moves one step at a time. The callbacks run
// on the Bluetooth task and only record what happened. The BLE tools share
// the radio: connections may stay up while they listen, but looking for a
// scanner makes way for them. The radio can look for one scanner at a time, so
// they and the pairing screen's search take turns.
#include <host/ble_gap.h>
#include <host/ble_gatt.h>
#include <atomic>
#include "Radio.h"
#include "DualBand.h"

// How often the radio looks for a scanner, in 0.625 ms.
#ifndef HEXDECK_LOOK_EVERY
#define HEXDECK_LOOK_EVERY 160
#endif
namespace airlink {
namespace air=dualband::air;
enum class Step : uint8_t { Idle, Connecting, Finding, Up };
struct Peer {
    std::atomic<Step> step{Step::Idle};
    std::atomic<uint16_t> handle{BLE_HS_CONN_HANDLE_NONE}, lines{0};
    std::atomic<uint32_t> since{0}, heardAt{0};
    std::atomic<bool> broke{false}, hungUp{false};     // hungUp: by this side, and already explained
    std::atomic<bool> padded{false};                   // a long packet came through
    bool widened=false;
    air::Scanner target{};
    uint32_t retryAt=0, greetedAt=0, askedAt=0;
    air::Slot &slot() { return air::slots[index()]; }
    int index() const;
    void go(Step s) { since=millis(); step=s; }
    // What went wrong last, for the C5 Link screen. Letters: A the call was refused,
    // B it ended without a connection, C the connection broke before it was
    // complete, D before the scanner said anything, E no news about the
    // connection, F the scanner said nothing in time, H a complete link broke. The
    // code is NimBLE's reason; the time is how long that step had lasted.
    void failed(char where,int code) { auto &s=slot(); s.lasted=millis()-since; s.where=where; s.code=code; }
    void hangUp() {
        if (step==Step::Connecting) ble_gap_conn_cancel();
        else if (handle!=BLE_HS_CONN_HANDLE_NONE) ble_gap_terminate(handle,BLE_ERR_REM_USER_CONN_TERM);
    }
};
inline Peer peers[air::Slots];
inline int Peer::index() const { return int(this-peers); }
inline std::atomic<bool> seeking{false};               // the pairing screen's search is on
inline uint32_t seekAt=0, restUntil=0;                 // restUntil: nobody looks for a scanner before that
inline int turn=0;                                     // who may use the radio next: a peer, or the search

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
inline void words(Peer &p,uint16_t conn,uint16_t from,const os_mbuf *m) {
    if (p.step==Step::Connecting) p.handle=conn;         // it was quicker than the connect event
    if (conn!=p.handle) return;
    if (p.step!=Step::Up) {
        if (m->om_len<5 || memcmp(m->om_data,"HXS1 ",5)) return;
        p.lines=from; p.padded=false;
        p.heardAt=millis();
        p.go(Step::Up);
    }
    p.heardAt=millis();
    if (m->om_len>=9 && !memcmp(m->om_data,"HXS1 PAD ",9)) { p.padded=true; return; }
    for (;m;m=SLIST_NEXT(m,om_next)) p.slot().received(m->om_data,m->om_len);
}
inline int sized(uint16_t,const ble_gatt_error*,uint16_t,void*) { return 0; }
inline int event(ble_gap_event *e,void *whose) {
    Peer &p=*static_cast<Peer*>(whose);
    switch (e->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (e->connect.status) { p.failed('B',e->connect.status); p.go(Step::Idle); break; }
        if (p.step!=Step::Connecting) break;           // it has already spoken
        p.handle=e->connect.conn_handle;
        p.go(Step::Finding);
        break;
    case BLE_GAP_EVENT_DISCONNECT:
        // A connection can break before it was ever reported.
        if (p.step!=Step::Connecting && e->disconnect.conn.conn_handle!=p.handle) break;
        if (!p.hungUp) p.failed(p.step==Step::Connecting?'C':p.step==Step::Up?'H':'D',e->disconnect.reason);
        p.hungUp=false;
        p.handle=BLE_HS_CONN_HANDLE_NONE; p.lines=0; p.broke=true;
        p.go(Step::Idle);
        break;
    case BLE_GAP_EVENT_NOTIFY_RX:
        if (e->notify_rx.om) words(p,e->notify_rx.conn_handle,e->notify_rx.attr_handle,e->notify_rx.om);
        break;
    default: break;
    }
    return 0;
}
inline void send(int slot,const char *line) {
    Peer &p=peers[slot];
    if (p.step!=Step::Up) return;
    const uint16_t conn=p.handle, to=p.lines;
    const int room=std::max(20,int(ble_att_mtu(conn))-3);
    for (int n=strlen(line);n>0;line+=room,n-=room)
        if (ble_gattc_write_no_rsp_flat(conn,to,line,std::min(n,room))) return;
}
inline void endSearch() { if (seeking.exchange(false)) ble_gap_disc_cancel(); }
// Stops looking for scanners, because a Bluetooth tool wants to listen.
inline void yield() {
    endSearch();
    for (auto &p:peers) if (p.step==Step::Connecting) {
        ble_gap_conn_cancel();
        for (int i=0;i<40 && p.step==Step::Connecting;++i) delay(10);
    }
    restUntil=millis()+3000;
}
inline void begin() { air::send=send; ble::makeWay=yield; }
// Drops the links so that Wi-Fi has the radio to itself. tick() brings them back.
inline void pause() {
    yield();
    for (auto &p:peers) if (p.step==Step::Up || p.step==Step::Finding) {
        p.hungUp=true; p.hangUp();
        for (int i=0;i<80 && p.step!=Step::Idle;++i) delay(10);
    }
    restUntil=millis()+3000;
}
inline bool due(uint32_t now,uint32_t at) { return int32_t(now-at)>=0; }
// Starts to connect. It tries for 10 s, which spans a survey, then rests, longer
// when there are other scanners: their links should not suffer.
inline bool dial(Peer &p,uint32_t now,uint8_t own) {
    auto &s=p.slot();
    p.target=s.who;
    ble_addr_t to{};
    to.type=p.target.type; memcpy(to.val,p.target.mac,6);
    ble_gap_conn_params c{};
    c.scan_itvl=HEXDECK_LOOK_EVERY; c.scan_window=HEXDECK_LOOK_EVERY*(air::looking?120:56)/160;      // a third of the time, so Wi-Fi keeps working
    c.itvl_min=24; c.itvl_max=40;            // 30 to 50 ms
    c.supervision_timeout=800;               // 8 s: the scanner's radio is often on Wi-Fi
    p.hungUp=false; p.greetedAt=0;
    p.go(Step::Connecting);
    p.retryAt=now+(air::looking?200:air::paired()>1?30000:14000);
    s.tries=s.tries+1;
    if (int rc=ble_gap_connect(own,&to,10000,&c,event,&p)) { p.failed('A',rc); p.go(Step::Idle); p.retryAt=now+1000; return false; }
    return true;
}
inline void tend(Peer &p,uint32_t now,const char *name) {
    auto &s=p.slot();
    const bool other=s.paired && memcmp(&p.target,&s.who,sizeof(p.target));   // paired anew meanwhile
    switch (p.step) {
    case Step::Up:
        if (!s.paired || other || int32_t(now-p.heardAt)>15000) { p.hangUp(); p.heardAt=now; break; }
        if (!p.greetedAt || now-p.greetedAt>5000) {
            char line[48];
            snprintf(line,sizeof(line),"HXS1 HI %s\n",name);
            send(p.index(),line);
            // Longer packets make a survey quicker, but the link works without:
            // the scanner sends a long one first, and every other try does without.
            if (!p.greetedAt) {
                p.widened=false;
                if (s.tries%2) { ble_gap_set_data_len(p.handle,251,2120); ble_gattc_exchange_mtu(p.handle,sized,nullptr); }
            }
            p.greetedAt=now?now:1;
        }
        if (p.padded && !p.widened) { p.widened=true; send(p.index(),"HXS1 WIDE\n"); }
        // The pairing screen shows how well the link gets through.
        if (air::looking && now-p.askedAt>2000) { int8_t rssi=0; p.askedAt=now; if (!ble_gap_conn_rssi(p.handle,&rssi)) s.rssi=rssi; }
        break;
    case Step::Finding:
        if (int32_t(now-p.since)>10000) { p.failed('F',0); p.hungUp=true; p.hangUp(); p.since=now; }
        break;
    case Step::Connecting:
        if (!s.paired || other || int32_t(now-p.since)>12000) { p.hangUp(); if (int32_t(now-p.since)>14000) { p.failed('E',0); p.go(Step::Idle); } }
        break;
    case Step::Idle: break;
    }
}
// Call from loop(). free: no survey, download or network login is using the radio.
inline void tick(uint32_t now,bool free,const char *name) {
    bool idle=true;
    for (int i=0;i<air::Slots;++i) {
        Peer &p=peers[i]; auto &s=air::slots[i];
        if (p.broke.exchange(false)) {
            s.line.length=0;
            dualband::lost(dualband::airPort(i));
            if (int32_t(p.retryAt-now)<200) p.retryAt=now+200;     // unless it was put off on purpose
        }
        const Step at=p.step;
        const bool other=s.paired && memcmp(&p.target,&s.who,sizeof(p.target));
        s.link=at==Step::Up && !other?air::Link::Up:s.paired?air::Link::Trying:air::Link::Off;
        idle&=at==Step::Idle;
    }
    const bool wanted=!dualband::pretend && (air::paired() || air::looking);
    if (!wanted && idle && !seeking) return;
    if (radio::bt.status!=radio::State::Ready || !ble_hs_synced()) {
        if (wanted && (free || air::looking) && now>2500) radio::begin(radio::bt);
        return;
    }
    bool dialling=false, waiting=false;
    for (auto &p:peers) {
        tend(p,now,name);
        dialling|=p.step==Step::Connecting;
        waiting|=p.slot().paired && p.step==Step::Idle;
    }
    const bool room=air::looking && air::paired()<air::Slots;
    if (seeking && (!room || (waiting && now-seekAt>6000))) endSearch();
    if (!wanted || dialling || seeking || !due(now,restUntil) || ble::listening || ble_gap_disc_active() || ble_gap_conn_active()) return;
    uint8_t own=0;
    if (ble_hs_id_infer_auto(0,&own)) return;
    for (int k=0;k<=air::Slots;++k) {
        const int who=(turn+k)%(air::Slots+1);
        if (who==air::Slots) {                   // the pairing screen: list who is near
            if (!room) continue;
            ble_gap_disc_params d{};
            d.passive=1; d.itvl=HEXDECK_LOOK_EVERY; d.window=HEXDECK_LOOK_EVERY*120/160;
            seekAt=now; seeking=true;
            if (ble_gap_disc(own,BLE_HS_FOREVER,&d,seen,nullptr)) { seeking=false; restUntil=now+1000; }
        } else {
            Peer &p=peers[who];
            if (!air::slots[who].paired || p.step!=Step::Idle || !due(now,p.retryAt) || (!free && !air::looking)) continue;
            dial(p,now,own);
        }
        turn=(who+1)%(air::Slots+1);
        return;
    }
}
}
