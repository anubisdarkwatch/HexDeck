#pragma once
// Live feeds for the 2.0 tools. Radio callbacks and the C5 link put events in
// small queues here and the tool screens take them out on the main loop.
// Everything only listens: nothing in this file sends Wi-Fi or Bluetooth frames
// except the ARP questions of LAN Scan, on a network the user has joined.
#include "Arsenal.h"
#ifdef ARDUINO
#include <Arduino.h>
#if !CONFIG_IDF_TARGET_ESP32H2        // no Wi-Fi in that one
#define LIVE_WIFI
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_netif.h>
#include <esp_netif_net_stack.h>
#include <lwip/etharp.h>
#endif
#endif

namespace live {
#ifdef ARDUINO
inline portMUX_TYPE lock=portMUX_INITIALIZER_UNLOCKED;
struct Guard { Guard() { portENTER_CRITICAL(&lock); } ~Guard() { portEXIT_CRITICAL(&lock); } };
#else
struct Guard { Guard() {} ~Guard() {} };
#endif
// Fixed queue. When it is full the newest event is dropped.
template<class T,unsigned N> struct Queue {
    T item[N];
    unsigned head=0,tail=0;
    void put(const T &t) { Guard g; if (head-tail<N) item[head++%N]=t; }
    bool take(T &t) { Guard g; if (head==tail) return false; t=item[tail++%N]; return true; }
    void clear() { Guard g; head=tail=0; }
};
// One Bluetooth advert. The address is in display order.
struct Advert { uint8_t mac[6]; bool random; int8_t rssi; uint8_t length, payload[31]; };
// One 25-byte drone Remote ID message and how it arrived.
enum Link : uint8_t { Bluetooth, Wifi, LongRange };
struct Rid { uint8_t mac[6]; int8_t rssi; Link link; uint8_t message[arsenal::RidSize]; };
struct Blow { arsenal::Kick kick; int8_t rssi; uint8_t channel; };
// A forged order or a flood of logins, for Deauth Alarm.
struct Ruse { arsenal::Trick trick; int8_t rssi; uint8_t channel; };
inline Queue<Ruse,8> ruses;
inline volatile bool wantTricks=false;
// A radio using a network name, for Fake AP.
struct Called { uint8_t mac[6]; int8_t rssi; uint8_t channel; char name[33]; };
inline Queue<Called,16> calls;
// A sign of a roadside camera. Channel 0: heard over Bluetooth.
struct Spotted { uint8_t mac[6]; int8_t rssi; uint8_t channel; bool random; arsenal::Sign sign; };
inline Queue<Spotted,16> spots;
inline volatile bool wantCameras=false;
// A camera, microphone or the like, for Room Check and Gadget Finder.
struct Found { uint8_t mac[6]; int8_t rssi; uint8_t channel; arsenal::Thing thing; };
inline Queue<Found,16> finds;
inline volatile bool wantThings=false;
// A camera sends hundreds of frames a second. Lets each radio through twice a second.
inline bool rested(const uint8_t *mac,uint32_t now) {
    static uint32_t who[32], when[32];
    const uint32_t key=arsenal::hash(mac,6);
    const int i=key%32;
    if (who[i]==key && now-when[i]<500) return false;
    who[i]=key; when[i]=now;
    return true;
}
// Signal Finder on a radio that is no access point: the strongest frame it sent.
inline volatile bool follow=false;
inline uint8_t followed[6]{};
inline volatile int followRssi=-128;
inline volatile bool wantNames=false;
// Beacons repeat ten times a second. Passes each radio and name once until the
// next forgetNames(), which the listening loop calls every few seconds.
inline uint32_t heardNames[64];
inline void forgetNames() { memset(heardNames,0,sizeof(heardNames)); }
inline bool news(const Called &c) {
    uint32_t key=(arsenal::hash(c.mac,6)*31)^arsenal::hash(reinterpret_cast<const uint8_t*>(c.name),strlen(c.name));
    auto &slot=heardNames[key%64];
    if (slot==key) return false;
    slot=key;
    return true;
}
inline Queue<Advert,24> adverts;
inline Queue<Rid,24> rids;
inline Queue<Blow,12> blows;
inline volatile uint32_t frames=0, kicks=0;    // Wi-Fi management frames heard, and deauths among them
inline volatile uint8_t channel=0;             // where the sniffer is listening
inline bool (*want)(const Advert &)=nullptr;   // which adverts to queue; called from the Bluetooth task
inline void offer(const Advert &a) { auto keep=want; if (keep && keep(a)) adverts.put(a); }
inline arsenal::Fix gps;
}

// ---- Wi-Fi sniffer on this chip's own radio ----
namespace sniff {
#if defined(LIVE_WIFI) && !CONFIG_IDF_TARGET_ESP32P4
constexpr bool Native=true;
inline const uint8_t *list=nullptr;
inline int count=0, at=0;
inline unsigned dwell=250;
inline uint32_t since=0;
inline bool running=false;
inline arsenal::Tricks tricks;                 // only the Wi-Fi task touches it while the sniffer runs
inline void heard(void *data,wifi_promiscuous_pkt_type_t type) {
    if (type!=WIFI_PKT_MGMT && !(type==WIFI_PKT_DATA && (live::follow || live::wantThings))) return;
    auto *packet=static_cast<wifi_promiscuous_pkt_t*>(data);
    int n=int(packet->rx_ctrl.sig_len)-4;     // without the checksum
    if (n<24) return;
    const uint8_t *f=packet->payload;
    live::frames=live::frames+1;
    if (live::follow) {
        if (!memcmp(f+10,live::followed,6) && packet->rx_ctrl.rssi>live::followRssi) live::followRssi=packet->rx_ctrl.rssi;
        return;
    }
    if (live::wantThings) {
        live::Found t{};
        t.thing=arsenal::thingFrame(f,n);
        if (t.thing==arsenal::Thing::None || !live::rested(f+10,millis())) return;
        memcpy(t.mac,f+10,6); t.rssi=packet->rx_ctrl.rssi; t.channel=packet->rx_ctrl.channel;
        live::finds.put(t);
        return;
    }
    if (live::wantCameras) {
        live::Spotted s{};
        s.sign=arsenal::cameraFrame(f,n);
        if (s.sign==arsenal::Sign::None) return;
        memcpy(s.mac,f+10,6); s.rssi=packet->rx_ctrl.rssi; s.channel=packet->rx_ctrl.channel;
        live::spots.put(s);
        return;
    }
    if (live::wantTricks) {
        live::Ruse r{};
        if (tricks.hear(f,n,packet->rx_ctrl.channel,millis(),r.trick)) { r.rssi=packet->rx_ctrl.rssi; r.channel=packet->rx_ctrl.channel; live::ruses.put(r); }
    }
    live::Blow b{};
    if (arsenal::kick(f,n,b.kick)) {
        live::kicks=live::kicks+1;
        b.rssi=packet->rx_ctrl.rssi; b.channel=packet->rx_ctrl.channel;
        live::blows.put(b);
        return;
    }
    if (live::wantNames) {
        live::Called c{};
        c.rssi=packet->rx_ctrl.rssi; c.channel=packet->rx_ctrl.channel;
        if (arsenal::announce(f,n,c.mac,c.name) && live::news(c)) live::calls.put(c);
        return;
    }
    live::Rid r{};
    r.link=live::Wifi; r.rssi=packet->rx_ctrl.rssi;
    memcpy(r.mac,f+10,6);
    arsenal::wifiRemoteId(f,n,[&](const uint8_t *m) { memcpy(r.message,m,sizeof(r.message)); live::rids.put(r); });
}
inline void stop() {
    if (!running) return;
    esp_wifi_set_promiscuous(false);
    running=false; live::channel=0;
}
// Listens on each channel of the list in turn for `each` milliseconds. Wi-Fi
// must be started, not connected and not scanning.
inline bool start(const uint8_t *channels,int n,unsigned each) {
    stop(); tricks.clear();
    // A device that has joined a network sends little but data frames.
    wifi_promiscuous_filter_t filter{uint32_t(live::follow || live::wantThings?WIFI_PROMIS_FILTER_MASK_MGMT|WIFI_PROMIS_FILTER_MASK_DATA:WIFI_PROMIS_FILTER_MASK_MGMT)};
    esp_wifi_set_promiscuous_filter(&filter);
    esp_wifi_set_promiscuous_rx_cb(heard);
    if (esp_wifi_set_promiscuous(true)!=ESP_OK) return false;
    list=channels; count=n; at=0; dwell=each; since=millis(); running=true;
    esp_wifi_set_channel(list[0],WIFI_SECOND_CHAN_NONE);
    live::channel=list[0];
    return true;
}
// Moves to the next channel when it is time. True when it moved.
inline bool tick(uint32_t now) {
    if (!running || count<2 || now-since<dwell) return false;
    since=now; at=(at+1)%count;
    // Channels the regulatory setting forbids are skipped on the next tick.
    if (esp_wifi_set_channel(list[at],WIFI_SECOND_CHAN_NONE)==ESP_OK) live::channel=list[at];
    return true;
}
#else
// The ESP32-P4 boards reach Wi-Fi through a companion chip that cannot pass raw frames.
constexpr bool Native=false;
inline void stop() {}
inline bool start(const uint8_t *,int,unsigned) { return false; }
inline bool tick(uint32_t) { return false; }
constexpr bool running=false;
#endif
inline bool active() { return running; }
}

// ---- who is on this network ----
namespace arp {
struct Host { uint32_t ip; uint8_t mac[6]; };   // ip in host order
constexpr int Max=64, Batch=8;                  // lwIP's own table holds ten entries
inline Host hosts[Max];
inline int found=0, next=0;                     // next: 0-255 first pass, 256-511 second
inline uint32_t base=0, sentAt=0;
inline bool running=false;
inline int progress() { return next*100/512; }
inline void add(uint32_t ip,const uint8_t *mac) {
    int i=0;
    while (i<found && hosts[i].ip!=ip) ++i;
    if (i==Max) return;
    if (i==found) ++found;
    hosts[i].ip=ip; memcpy(hosts[i].mac,mac,6);
    for (;i && hosts[i-1].ip>hosts[i].ip;--i) std::swap(hosts[i-1],hosts[i]);
}
#ifdef LIVE_WIFI
// lwIP's table may only be touched on its own task.
struct Round { uint32_t base; int first; bool ask; int got; Host hit[Batch]; };
inline esp_err_t onStack(void *context) {
    auto &r=*static_cast<Round*>(context);
    auto *netif=static_cast<struct netif*>(esp_netif_get_netif_impl(WiFi.STA.netif()));
    if (!netif) return ESP_FAIL;
    for (int i=0;i<Batch;++i) {
        int host=(r.first+i)&255;
        if (!host || host==255) continue;
        ip4_addr_t ip; ip.addr=htonl(r.base|host);
        if (r.ask) { etharp_request(netif,&ip); continue; }
        struct eth_addr *mac=nullptr; const ip4_addr_t *known=nullptr;
        if (etharp_find_addr(netif,&ip,&mac,&known)>=0 && mac) {
            r.hit[r.got].ip=r.base|host;
            memcpy(r.hit[r.got++].mac,mac->addr,6);
        }
    }
    return ESP_OK;
}
inline void start() {
    found=next=0;
    uint32_t own=ntohl(uint32_t(WiFi.localIP()));
    base=own&0xFFFFFF00u;
    uint8_t mac[6]{};
    WiFi.macAddress(mac);
    add(own,mac);
    running=own!=0; sentAt=0;
}
// Asks eight addresses, waits a moment, then collects the answers.
inline bool tick(uint32_t now) {
    if (!running || (sentAt && now-sentAt<110)) return false;
    static Round r;
    if (sentAt) {
        r={}; r.base=base; r.first=next;
        esp_netif_tcpip_exec(onStack,&r);
        for (int i=0;i<r.got;++i) add(r.hit[i].ip,r.hit[i].mac);
        next+=Batch;
    }
    if (next>=512) { running=false; return true; }
    r={}; r.base=base; r.first=next; r.ask=true;
    esp_netif_tcpip_exec(onStack,&r);
    sentAt=now?now:1;
    return true;
}
#else
inline void start() {}
inline bool tick(uint32_t) { return false; }
#endif
}
