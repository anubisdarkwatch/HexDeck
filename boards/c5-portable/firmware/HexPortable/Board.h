#pragma once
// One sketch, three boards. build.sh passes a flag for the XIAO and the T-Dongle.
#include <Arduino.h>
constexpr int ButtonPin=28;                    // BOOT
#if defined(HEXPORTABLE_TDONGLE)
constexpr char Board[]="T-Dongle-C5";
constexpr int LedClock=4, LedData=5;           // APA102
namespace lcd {
constexpr int Mosi=2, Sck=6, Miso=7, Cs=10, Dc=3, Rst=1, Backlight=0;    // backlight is active low
}
#elif defined(HEXPORTABLE_XIAO)
constexpr char Board[]="XIAO ESP32C5";
#else
constexpr char Board[]="ESP32-C5";
#endif
