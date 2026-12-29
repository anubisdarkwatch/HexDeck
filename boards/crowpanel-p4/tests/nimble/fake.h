// A made-up NimBLE stack: just the calls AirLink.h, Radio.h and the C5
// scanner's Air.h make, with both ends of the link in one program.
#pragma once
#include <algorithm>
#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
uint32_t millis();
void delay(int);
struct portMUX_TYPE {};
#define portMUX_INITIALIZER_UNLOCKED {}
#define portENTER_CRITICAL(x) ((void)0)
#define portEXIT_CRITICAL(x) ((void)0)
constexpr int pdPASS=1;
inline int xTaskCreate(void (*f)(void*),const char*,int,void *arg,int,void*) { f(arg); return pdPASS; }
inline void vTaskDelete(void*) {}
struct String : std::string { using std::string::string; String(const std::string &s):std::string(s) {} String() {} };
struct Stream {
    virtual ~Stream() {}
    virtual size_t write(uint8_t)=0;
    virtual size_t write(const uint8_t*,size_t)=0;
    virtual int available()=0, read()=0, peek()=0;
    void print(const char *s) { write(reinterpret_cast<const uint8_t*>(s),strlen(s)); }
};

constexpr int BLE_HS_CONN_HANDLE_NONE=0xFFFF, BLE_ERR_REM_USER_CONN_TERM=0x13, BLE_HS_FOREVER=0x7FFFFFFF, BLE_HS_EDONE=14, BLE_HS_ENOTCONN=7, BLE_UUID_TYPE_128=128;
constexpr int BLE_HCI_ADV_RPT_EVTYPE_ADV_IND=0, BLE_HCI_ADV_RPT_EVTYPE_DIR_IND=1;
enum { BLE_GAP_EVENT_CONNECT, BLE_GAP_EVENT_DISCONNECT, BLE_GAP_EVENT_DISC, BLE_GAP_EVENT_DISC_COMPLETE, BLE_GAP_EVENT_NOTIFY_RX };
struct os_mbuf { uint8_t *om_data; uint16_t om_len; os_mbuf *next; };
#define SLIST_NEXT(m,field) ((m)->next)
struct ble_addr_t { uint8_t type, val[6]; };
constexpr int BLE_GAP_ROLE_SLAVE=1;
struct ble_gap_conn_desc { uint16_t conn_handle; uint8_t role=BLE_GAP_ROLE_SLAVE; };
struct ble_gap_event {
    int type;
    struct { int status; uint16_t conn_handle; } connect;
    struct { int reason; ble_gap_conn_desc conn; } disconnect;
    struct { int event_type; ble_addr_t addr; int rssi; const uint8_t *data; int length_data; } disc;
    struct { int reason; } disc_complete;
    struct { os_mbuf *om; uint16_t conn_handle, attr_handle; } notify_rx;
};
typedef int ble_gap_event_fn(ble_gap_event*,void*);
struct ble_gap_disc_params { int passive,filter_duplicates,itvl,window; };
struct ble_gap_conn_params { int scan_itvl,scan_window,itvl_min,itvl_max,latency,supervision_timeout; };
struct ble_uuid_t { uint8_t type; };
struct ble_uuid128_t { ble_uuid_t u; uint8_t value[16]; };
struct ble_gatt_error { int status; };
typedef int ble_gatt_mtu_fn(uint16_t,const ble_gatt_error*,uint16_t,void*);

// ---- the scanner's Arduino BLE library ----
struct BLEServer; struct BLECharacteristic;
struct BLEServerCallbacks { virtual ~BLEServerCallbacks() {} virtual void onConnect(BLEServer*,ble_gap_conn_desc*) {} virtual void onDisconnect(BLEServer*,ble_gap_conn_desc*) {} };
struct BLECharacteristicCallbacks { virtual ~BLECharacteristicCallbacks() {} virtual void onWrite(BLECharacteristic*,ble_gap_conn_desc*) {} };
struct BLECharacteristic {
    enum { PROPERTY_WRITE=1, PROPERTY_WRITE_NR=2, PROPERTY_NOTIFY=4 };
    BLECharacteristicCallbacks *callbacks=nullptr; String value; std::string uuid;
    void setCallbacks(BLECharacteristicCallbacks *c) { callbacks=c; }
    String getValue() { return value; }
    uint16_t getHandle() { return 42; }
};
struct BLEService { BLECharacteristic chr; BLECharacteristic *createCharacteristic(const char *u,int) { chr.uuid=u; return &chr; } void start() {} };
struct BLEServer { BLEServerCallbacks *callbacks=nullptr; BLEService service; void setCallbacks(BLEServerCallbacks *c) { callbacks=c; }
    void advertiseOnDisconnect(bool) {} BLEService *createService(const char*) { return &service; } };
struct BLEUUID { std::string s; BLEUUID(const char *t):s(t) {} };
inline std::vector<uint8_t> uuidBytes(const std::string &s) {       // as sent: last byte first
    std::vector<uint8_t> b; std::string hex; for (char c:s) if (c!='-') hex+=c;
    for (int i=30;i>=0;i-=2) b.push_back(uint8_t(std::stoi(hex.substr(i,2),nullptr,16)));
    return b;
}
struct BLEAdvertisementData { std::vector<uint8_t> raw;
    void setFlags(uint8_t f) { raw.insert(raw.end(),{2,1,f}); }
    void setCompleteServices(BLEUUID u) { auto b=uuidBytes(u.s); raw.push_back(17); raw.push_back(7); raw.insert(raw.end(),b.begin(),b.end()); }
    void setShortName(const char *n) { raw.push_back(1+strlen(n)); raw.push_back(8); raw.insert(raw.end(),n,n+strlen(n)); } };
struct BLEAdvertising { std::vector<uint8_t> raw; bool on=false;
    void setAdvertisementData(BLEAdvertisementData &d) { raw=d.raw; } void setMinInterval(int) {} void setMaxInterval(int) {}
    bool start() { return on=true; } bool stop() { on=false; return true; } };

namespace fake {
inline BLEServer server; inline BLEAdvertising adverts;
constexpr uint8_t Mac[6]={0x1f,0x82,0x33,0x22,0x11,0xa0};
inline ble_gap_event_fn *listener=nullptr, *link=nullptr;
inline void *whose=nullptr;          // what was given with the call
inline int breaks=0;                 // connections that break before they are reported
inline bool scanning=false, calling=false, joined=false, inRange=true;
inline int blocks=24, notes=0, mtu=23, dialled=0;
inline ble_gatt_mtu_fn *onMtu=nullptr; 
inline bool quiet=false;             // the scanner's stack does not report connections
inline bool shortOnly=false;         // long packets get lost
inline int longest=0;
inline void drop() {
    if (!joined) return;
    joined=false; mtu=23;
    ble_gap_conn_desc d{7}; if (!quiet) server.callbacks->onDisconnect(&server,&d);
    ble_gap_event e{}; e.type=BLE_GAP_EVENT_DISCONNECT; e.disconnect.conn.conn_handle=7; link(&e,whose);
}
// The second and third scanner: each takes a call at once, keeps what it is sent, and says what it is told to.
struct Box {
    uint8_t mac[6]; uint16_t handle; int rssi; bool there=false, joined=false, calling=false; std::string got;
    ble_gap_event_fn *link=nullptr; void *whose=nullptr;
    void say(const std::string &text) {
        for (size_t i=0;joined && i<text.size();i+=20) {
            std::string part=text.substr(i,20); os_mbuf m{reinterpret_cast<uint8_t*>(&part[0]),uint16_t(part.size()),nullptr};
            ble_gap_event e{}; e.type=BLE_GAP_EVENT_NOTIFY_RX; e.notify_rx.om=&m; e.notify_rx.conn_handle=handle; e.notify_rx.attr_handle=43; link(&e,whose);
        }
    }
    void drop() { if (!joined) return; joined=false; ble_gap_event e{}; e.type=BLE_GAP_EVENT_DISCONNECT; e.disconnect.conn.conn_handle=handle; link(&e,whose); }
};
inline Box box{{0x9c,0x41,1,2,3,4},8,-61}, box3{{0x07,0xd3,5,6,7,8},9,-70};
inline Box *boxes[]={&box,&box3};
inline Box *boxOf(uint16_t h) { for (auto b:boxes) if (b->handle==h) return b; return nullptr; }
// What the radios do between two passes of the loops.
inline void air() {
    blocks=24;
    for (auto b:boxes) {
    if (scanning && b->there && !b->joined) {
        ble_gap_event e{}; e.type=BLE_GAP_EVENT_DISC; memcpy(e.disc.addr.val,b->mac,6); e.disc.rssi=b->rssi; e.disc.data=adverts.raw.data(); e.disc.length_data=adverts.raw.size();
        listener(&e,nullptr);
    }
    if (b->calling && b->there) {
        b->calling=false; b->joined=true;
        ble_gap_event e{}; e.type=BLE_GAP_EVENT_CONNECT; e.connect.conn_handle=b->handle; b->link(&e,b->whose);
    }
    }
    if (scanning && adverts.on && inRange) {
        ble_gap_event e{}; e.type=BLE_GAP_EVENT_DISC; memcpy(e.disc.addr.val,Mac,6); e.disc.rssi=-44; e.disc.data=adverts.raw.data(); e.disc.length_data=adverts.raw.size();
        listener(&e,nullptr);
    }
    if (calling && adverts.on && inRange && breaks) {
        --breaks; calling=false;
        ble_gap_event e{}; e.type=BLE_GAP_EVENT_DISCONNECT; e.disconnect.reason=574; e.disconnect.conn.conn_handle=9; link(&e,whose);
    }
    if (calling && adverts.on && inRange) {
        calling=false; joined=true; adverts.on=false;
        ble_gap_conn_desc d{7}; if (!quiet) server.callbacks->onConnect(&server,&d);
        ble_gap_event e{}; e.type=BLE_GAP_EVENT_CONNECT; e.connect.conn_handle=7; link(&e,whose);
    }
    if (onMtu) { auto f=onMtu; onMtu=nullptr; mtu=256; ble_gatt_error e{0}; f(7,&e,256,nullptr); }
}
}
struct BLEDevice {
    static bool init(const char*) { return true; } static void deinit(bool) {}
    static BLEServer *createServer() { return &fake::server; }
    static BLEAdvertising *getAdvertising() { return &fake::adverts; }
};
struct ble_gap_event_listener {};
inline int ble_gap_event_listener_register(ble_gap_event_listener*,ble_gap_event_fn*,void*) { return 0; }
inline int ble_gap_event_listener_unregister(ble_gap_event_listener*) { return 0; }
inline bool ble_hs_synced() { return true; }
inline int ble_hs_id_infer_auto(int,uint8_t *t) { *t=0; return 0; }
inline int ble_gap_disc_active() { return fake::scanning; }
inline int ble_gap_conn_active() { return fake::calling || fake::box.calling || fake::box3.calling; }
inline int ble_gap_conn_rssi(uint16_t h,int8_t *r) { auto b=fake::boxOf(h); *r=b?b->rssi:-44; return 0; }
inline int ble_gap_conn_find(uint16_t h,ble_gap_conn_desc *d) { if (!fake::joined || h!=7) return 7; *d={h}; return 0; }
inline int ble_gap_adv_active() { return fake::adverts.on; }
inline int ble_gap_disc(uint8_t,int,ble_gap_disc_params*,ble_gap_event_fn *f,void*) { if (fake::scanning || fake::calling) return 15; fake::scanning=true; fake::listener=f; return 0; }
inline int ble_gap_disc_cancel() { fake::scanning=false; return 0; }
inline int ble_gap_connect(uint8_t,const ble_addr_t *a,int,ble_gap_conn_params*,ble_gap_event_fn *f,void *arg) {
    if (fake::scanning || ble_gap_conn_active()) return 15;
    for (auto b:fake::boxes) if (!memcmp(a->val,b->mac,6)) { assert(!b->joined); b->link=f; b->whose=arg; b->calling=true; return 0; }
    if (fake::joined) return 15;
    fake::whose=arg;
    ++fake::dialled; fake::link=f; fake::calling=!memcmp(a->val,fake::Mac,6); return 0; }
inline int ble_gap_conn_cancel() { for (auto b:fake::boxes) if (b->calling) { b->calling=false; ble_gap_event e{}; e.type=BLE_GAP_EVENT_CONNECT; e.connect.status=9; b->link(&e,b->whose); return 0; }
    if (!fake::calling) return 2; fake::calling=false; ble_gap_event e{}; e.type=BLE_GAP_EVENT_CONNECT; e.connect.status=9; fake::link(&e,fake::whose); return 0; }
inline int ble_gap_terminate(uint16_t h,int) { if (auto b=fake::boxOf(h)) b->drop(); else fake::drop(); return 0; }
inline int ble_gap_set_data_len(uint16_t,int,int) { return 0; }
inline int ble_att_mtu(uint16_t h) { if (fake::boxOf(h)) return 256;
    return fake::mtu; }
inline int os_msys_num_free() { return fake::blocks; }
inline int ble_gattc_exchange_mtu(uint16_t h,ble_gatt_mtu_fn *f,void*) { if (fake::boxOf(h)) return 0; fake::onMtu=f; return 0; }
inline int ble_gattc_write_no_rsp_flat(uint16_t h,uint16_t to,const void *p,uint16_t n) {
    if (auto b=fake::boxOf(h)) { assert(to==43 && b->joined); b->got.append(static_cast<const char*>(p),n); return 0; }
    assert(to==42 && n<=fake::mtu-3);
    if (!fake::joined) return 7;
    auto &c=fake::server.service.chr; c.value.assign(static_cast<const char*>(p),n); ble_gap_conn_desc d{7}; c.callbacks->onWrite(&c,&d); return 0; }
inline os_mbuf *ble_hs_mbuf_from_flat(const void *p,uint16_t n) { auto d=new uint8_t[n]; memcpy(d,p,n); return new os_mbuf{d,n,nullptr}; }
inline int ble_gatts_notify_custom(uint16_t,uint16_t chr,os_mbuf *m) {
    assert(chr==42 && m->om_len<=fake::mtu-3);
    ble_gap_event e{}; e.type=BLE_GAP_EVENT_NOTIFY_RX; e.notify_rx.om=m; e.notify_rx.conn_handle=7; e.notify_rx.attr_handle=chr; fake::longest=std::max<int>(fake::longest,m->om_len);
    --fake::blocks; ++fake::notes; if (fake::joined && !(fake::shortOnly && m->om_len>20)) fake::link(&e,fake::whose);
    delete[] m->om_data; delete m; return 0; }
