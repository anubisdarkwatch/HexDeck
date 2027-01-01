#pragma once
// Stands in for the radio side of the Bluetooth link. The real one is tested
// with a made-up stack in boards/crowpanel-p4/tests/air.cpp.
#include "DualBand.h"
namespace airlink {
inline int pauses=0;
inline void begin() {}
inline void pause() { ++pauses; }
inline void tick(uint32_t,bool,const char *) {}
}
