#pragma once
// Replaces the firmware's Radio.h and the update code in the host test.
#include "WiFi.h"
#include "Advertisement.h"
#include "Live.h"
#include "Ota.h"
namespace radio {
enum class State { Cold, Starting, Ready, Failed };
struct Stack { State status=State::Cold; };
inline Stack wifi;
inline void begin(Stack &s) { if (s.status==State::Cold) s.status=State::Ready; }
inline bool station() { return true; }
}
namespace ble {
constexpr int Limit=96, Pending=-1;
struct Device { char address[18], name[32]; int rssi; bool randomAddress, connectable; uint8_t payload[31], length; };
inline Device devices[Limit];
inline std::atomic<int> reason{Pending};
inline bool listening=false;
inline bool start() { reason=0; return true; }
inline void cancel() {}
inline int finish() { return 0; }
inline bool listen(bool (*want)(const live::Advert &)) { live::want=want; return listening=true; }
inline void unlisten() { listening=false; live::want=nullptr; }
inline void release() { unlisten(); }
}
namespace ota {
inline std::atomic<State> state{State::Idle};
inline std::atomic<int> percent{0};
inline std::atomic<const char*> problem{""};
inline Release release{};
inline void start(State s) { state=s; }
inline Last lastTry;
inline Last &last() { return lastTry; }
inline void step(Stage,int=0) {}
inline void settle(uint32_t) {}
inline void undo() {}
}
