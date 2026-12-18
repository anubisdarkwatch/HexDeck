#pragma once
#include <BLEDevice.h>
#include <BLEScan.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <atomic>
#include "Advertisement.h"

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
inline bool ensure(Stack &stack) {
    if (wifi.status==State::Starting || bt.status==State::Starting) return false;
    if (stack.status==State::Ready) return true;
    if (stack.status==State::Failed) return false;
    stack.status=State::Starting;
    if (xTaskCreate(initialize,"radio-start",8192,&stack,2,nullptr)!=pdPASS) {
        stack.status=State::Cold;
        return false;
    }
    uint32_t began=millis();
    while (stack.status==State::Starting && millis()-began<10000) delay(15);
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
}
