#pragma once
// Replaces the firmware's Radio.h: Bluetooth adverts come from the portable C5.
#include "WiFi.h"
#include "Advertisement.h"
#include "Live.h"
#include "Ota.h"
namespace radio {
enum class State { Cold, Starting, Ready, Failed };
struct Stack { State status=State::Ready; };
inline Stack wifi, bt;
inline void begin(Stack &) {}
inline bool station() { return true; }
}
namespace ble {
constexpr int Limit=96, Pending=-1;
struct Device { char address[18], name[32]; int rssi; bool randomAddress, connectable; uint8_t payload[31], length; };
inline Device devices[Limit];
inline int found=0;
inline std::atomic<int> reason{Pending};
inline bool listening=false, collecting=false;
inline uint32_t began=0;
inline void want() { port::tell({'b',uint8_t(listening || collecting)}); }     // also after a new connection
inline bool start() { found=0; reason=Pending; collecting=true; began=millis(); want(); return true; }
inline void cancel() { collecting=false; want(); }
inline void tick() { if (collecting && millis()-began>=6000) { collecting=false; reason=0; want(); } }
inline int finish() {
    std::sort(devices,devices+found,[](const Device &a,const Device &b) { return a.rssi>b.rssi; });
    return found;
}
inline bool listen(bool (*wanted)(const live::Advert &)) {
    if (!listening) { live::adverts.clear(); listening=true; want(); }
    live::want=wanted;
    return true;
}
inline void unlisten() { if (listening) { listening=false; live::want=nullptr; want(); } }
inline void release() { unlisten(); }
inline void heard(const uint8_t *p,size_t n) {           // a B frame
    for (size_t i=1;i+9<=n && i+9+p[i+8]<=n;i+=9+p[i+8]) {
        live::Advert a{};
        memcpy(a.mac,p+i,6); a.random=p[i+6]&1; a.rssi=int8_t(p[i+7]); a.length=std::min<int>(p[i+8],31);
        memcpy(a.payload,p+i+9,a.length);
        if (listening) live::offer(a);
        if (!collecting) continue;
        char text[18]; snprintf(text,18,"%02x:%02x:%02x:%02x:%02x:%02x",a.mac[0],a.mac[1],a.mac[2],a.mac[3],a.mac[4],a.mac[5]);
        int k=0;
        while (k<found && (devices[k].randomAddress!=a.random || strcmp(devices[k].address,text))) ++k;
        if (k==Limit) continue;
        if (k==found) ++found;
        Device &d=devices[k]; d={};
        strcpy(d.address,text); d.rssi=a.rssi; d.randomAddress=a.random; d.connectable=p[i+6]&2;
        d.length=a.length; memcpy(d.payload,a.payload,a.length);
        const auto fields=adv::decode(d.payload,d.length);
        snprintf(d.name,sizeof(d.name),"%s",fields.name.empty()?"[Unnamed]":fields.name.c_str());
    }
}
}
namespace ota {
inline std::atomic<State> state{State::Idle};
inline std::atomic<int> percent{0};
inline std::atomic<const char*> problem{""};
inline Release release{};
inline void start(State) {}
inline void settle(uint32_t) {}
inline void undo() {}
}
