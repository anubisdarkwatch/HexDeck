#pragma once
#include <BLEDevice.h>
#include <BLEScan.h>
#if defined(CONFIG_NIMBLE_ENABLED)
#include <host/ble_hs.h>
#include <host/ble_gap.h>
#endif
#include <WiFi.h>
#include <esp_wifi.h>
#include <atomic>
#include "Advertisement.h"
#include "Live.h"

namespace radio {
// Wi-Fi and BLE share one 2.4 GHz radio. Initialize each stack once and
// serialize startup, even when the user opens BLE first.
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
// The Arduino BLE library runs on Bluedroid (ESP32) and NimBLE (ESP32-S3), so
// the Lite boards scan through it rather than a host stack's own API.
constexpr int Limit=64;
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
static unsigned generation=0;
class Listener : public BLEAdvertisedDeviceCallbacks {
public:
    unsigned owner=0;
    void onResult(BLEAdvertisedDevice report) override {
        String text=report.getAddress().toString();
        bool random=(report.getAddressType()&1)!=0;
        portENTER_CRITICAL(&lock);
        if (owner==generation && reason==Pending) {
            int i=0;
            while (i<found && (random!=devices[i].randomAddress ||
                   strncmp(text.c_str(),devices[i].address,17)!=0)) ++i;
            if (i<Limit) {
                if (i==found) ++found;
                Device &d=devices[i];
                snprintf(d.address,sizeof(d.address),"%s",text.c_str());
                d.randomAddress=random;
                d.rssi=report.getRSSI();
                d.connectable=report.isConnectable();
                d.length=std::min<size_t>(report.getPayloadLength(),sizeof(d.payload));
                if (d.length) memcpy(d.payload,report.getPayload(),d.length);
            }
        }
        portEXIT_CRITICAL(&lock);
    }
};
static Listener listener;
static void complete(BLEScanResults) {
    if (listener.owner==generation) reason.store(0);
}
inline bool start() {
    if (!radio::ensure(radio::bt)) return false;
    BLEScan *scan=BLEDevice::getScan();
    if (!scan || scan->isScanning()) return false;
    portENTER_CRITICAL(&lock);
    ++generation;
    listener.owner=generation;
    found=0;
    reason=Pending;
    portEXIT_CRITICAL(&lock);
    scan->setAdvertisedDeviceCallbacks(&listener,false,false);
    scan->setActiveScan(false);
    scan->setInterval(100);
    scan->setWindow(85);
    scan->clearResults();
    return scan->start(6,complete,false);
}
inline void cancel() {
    portENTER_CRITICAL(&lock);
    ++generation;
    portEXIT_CRITICAL(&lock);
    if (auto *scan=BLEDevice::getScan()) scan->stop();
}
inline int finish() {
    if (reason.load()!=0) return -1;
    if (auto *scan=BLEDevice::getScan()) scan->clearResults();
    for (int i=0;i<found;++i) {
        Device &d=devices[i];
        const auto fields=adv::decode(d.payload,d.length);
        snprintf(d.name,sizeof(d.name),"%s",fields.name.empty()?"[Unnamed]":fields.name.c_str());
    }
    std::sort(devices,devices+found,[](const Device &a,const Device &b){return a.rssi>b.rssi;});
    return found;
}
// ---- continuous listening for the live tools ----
// Every advert goes to live::offer(), which queues the ones a tool asked for.
static bool listening=false;
#if defined(CONFIG_NIMBLE_ENABLED)
// On NimBLE the library keeps every device it hears, so a long listen would
// fill the memory. Ask the host stack directly instead.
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
#else
class Ear : public BLEAdvertisedDeviceCallbacks {
public:
    void onResult(BLEAdvertisedDevice report) override {
        live::Advert a{};
        String text=report.getAddress().toString();
        for (int i=0;i<6 && int(text.length())>=3*i+2;++i) a.mac[i]=strtoul(text.c_str()+3*i,nullptr,16);
        a.random=(report.getAddressType()&1)!=0;
        a.rssi=report.getRSSI();
        a.length=std::min<size_t>(report.getPayloadLength(),sizeof(a.payload));
        if (a.length) memcpy(a.payload,report.getPayload(),a.length);
        live::offer(a);
    }
};
static Ear ear;
inline bool listen(bool (*want)(const live::Advert &)) {
    if (listening) return true;
    if (!radio::ensure(radio::bt)) return false;
    BLEScan *scan=BLEDevice::getScan();
    if (!scan || scan->isScanning()) return false;
    live::adverts.clear();
    live::want=want;
    scan->setAdvertisedDeviceCallbacks(&ear,true,false);
    scan->setActiveScan(false);
    scan->setInterval(100);
    scan->setWindow(85);
    scan->clearResults();
    listening=scan->start(0,nullptr,false);
    return listening;
}
inline void unlisten() {
    if (!listening) return;
    listening=false;
    live::want=nullptr;
    if (auto *scan=BLEDevice::getScan()) scan->stop();
}
#endif
// Shuts the Bluetooth library down so LongRange.h can use the radio controller.
// The next use of Bluetooth starts it again.
inline void release() {
    unlisten();
    if (radio::bt.status!=radio::State::Ready) return;
    BLEDevice::deinit(false);
    radio::bt.status=radio::State::Cold;
}
}
