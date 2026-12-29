#pragma once
#include <BLEDevice.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <host/ble_gap.h>
#include <atomic>
#include "Advertisement.h"
#include "Live.h"

namespace radio {
// T-Display-P4 uses the same hosted C6 transport for both stacks. Initialize each
// stack once and serialize startup, even when the user opens BLE first.
enum class State { Cold, Starting, Ready, Failed };
struct Stack {
    bool bluetooth;
    std::atomic<State> status{State::Cold};
};
static Stack wifi{false}, bt{true};
static void initialize(void *arg) {
    auto &stack=*static_cast<Stack*>(arg);
    bool ok=stack.bluetooth ? BLEDevice::init("") : WiFi.mode(WIFI_STA);
    stack.status.store(ok ? State::Ready : State::Failed);
    vTaskDelete(nullptr);
}
inline bool starting() { return wifi.status==State::Starting || bt.status==State::Starting; }
// Starts a stack without waiting for it.
inline void begin(Stack &stack) {
    if (starting() || stack.status!=State::Cold) return;
    stack.status=State::Starting;
    if (xTaskCreate(initialize,"radio-start",8192,&stack,2,nullptr)!=pdPASS) stack.status=State::Cold;
}
inline bool ensure(Stack &stack) {
    uint32_t began=millis();
    while (starting() && millis()-began<10000) delay(15);      // the other one may be on its way
    begin(stack);
    while (stack.status==State::Starting && millis()-began<20000) delay(15);
    return stack.status==State::Ready;
}
inline bool station() {
    return ensure(wifi);
}
}

namespace ble {
inline void (*makeWay)()=nullptr;    // AirLink.h stops looking for a scanner
constexpr int Limit=96;
struct Device {
    char address[18], name[32];
    int rssi;
    bool randomAddress, connectable;
    uint8_t payload[31], length;
};
static Device devices[Limit];
static int found=0;
constexpr int Pending=-1;
static std::atomic<int> reason{Pending};
static portMUX_TYPE lock=portMUX_INITIALIZER_UNLOCKED;
static uintptr_t generation=0;
static int receive(ble_gap_event *event, void *context) {
    portENTER_CRITICAL(&lock);
    if (reinterpret_cast<uintptr_t>(context)==generation && reason==Pending) {
        if (event->type==BLE_GAP_EVENT_DISC_COMPLETE) {
            reason.store(event->disc_complete.reason);
        } else if (event->type==BLE_GAP_EVENT_DISC) {
            auto &report=event->disc;
            // Save the address bytes first. Format them on the UI task.
            int i=0;
            bool random=(report.addr.type&1)!=0;
            while (i<found && (random!=devices[i].randomAddress ||
                   memcmp(report.addr.val,devices[i].address,6)!=0)) ++i;
            if (i<Limit) {
                if (i==found) ++found;
                Device &d=devices[i];
                memcpy(d.address,report.addr.val,6);
                d.randomAddress=random;
                d.rssi=report.rssi;
                d.connectable=report.event_type==BLE_HCI_ADV_RPT_EVTYPE_ADV_IND ||
                              report.event_type==BLE_HCI_ADV_RPT_EVTYPE_DIR_IND;
                d.length=std::min<size_t>(report.length_data,sizeof(d.payload));
                if (d.length) memcpy(d.payload,report.data,d.length);
            }
        }
    }
    portEXIT_CRITICAL(&lock);
    return 0;
}
inline bool start() {
    if (!radio::ensure(radio::bt) || !ble_hs_synced()) return false;
    if (makeWay) makeWay();
    uint8_t type=0;
    if (ble_hs_id_infer_auto(0,&type)) return false;
    ble_gap_disc_params params{};
    params.passive=1;
    params.filter_duplicates=1;
    params.itvl=160;
    params.window=136;
    portENTER_CRITICAL(&lock);
    ++generation;
    found=0;
    reason=Pending;
    portEXIT_CRITICAL(&lock);
    return ble_gap_disc(type,6000,&params,receive,reinterpret_cast<void*>(generation))==0;
}
inline void cancel() {
    portENTER_CRITICAL(&lock);
    ++generation;
    portEXIT_CRITICAL(&lock);
    ble_gap_disc_cancel();
}
inline int finish() {
    if (reason.load()!=0) return -1;
    for (int i=0;i<found;++i) {
        Device &d=devices[i];
        uint8_t raw[6];
        memcpy(raw,d.address,6);
        snprintf(d.address,sizeof(d.address),"%02x:%02x:%02x:%02x:%02x:%02x",
                 raw[5],raw[4],raw[3],raw[2],raw[1],raw[0]);
        const auto fields=adv::decode(d.payload,d.length);
        snprintf(d.name,sizeof(d.name),"%s",fields.name.empty()?"[Unnamed]":fields.name.c_str());
    }
    std::sort(devices,devices+found,[](const Device &a,const Device &b){return a.rssi>b.rssi;});
    return found;
}
// ---- continuous listening for the live tools ----
// Every advert goes to live::offer(), which queues the ones a tool asked for.
static bool listening=false;
static int hear(ble_gap_event *event,void *) {
    if (event->type!=BLE_GAP_EVENT_DISC) return 0;
    auto &report=event->disc;
    live::Advert a{};
    for (int i=0;i<6;++i) a.mac[i]=report.addr.val[5-i];
    a.random=(report.addr.type&1)!=0;
    a.rssi=report.rssi;
    a.length=std::min<size_t>(report.length_data,sizeof(a.payload));
    if (a.length) memcpy(a.payload,report.data,a.length);
    live::offer(a);
    return 0;
}
inline bool listen(bool (*want)(const live::Advert &)) {
    if (listening) return true;
    if (!radio::ensure(radio::bt) || !ble_hs_synced()) return false;
    if (makeWay) makeWay();
    uint8_t type=0;
    if (ble_hs_id_infer_auto(0,&type)) return false;
    ble_gap_disc_params params{};
    params.passive=1;
    params.itvl=160;
    params.window=136;
    live::adverts.clear();
    live::want=want;
    listening=ble_gap_disc(type,BLE_HS_FOREVER,&params,hear,nullptr)==0;
    return listening;
}
inline void unlisten() {
    if (!listening) return;
    ble_gap_disc_cancel();
    listening=false;
    live::want=nullptr;
}
// Shuts the Bluetooth library down so LongRange.h can use the radio controller.
// The next use of Bluetooth starts it again.
inline void release() {
    unlisten();
    if (radio::bt.status!=radio::State::Ready) return;
    BLEDevice::deinit(false);
    radio::bt.status=radio::State::Cold;
}
}
