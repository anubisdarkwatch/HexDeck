#pragma once
// One sketch, three ESP32-C5 boards. build.sh passes one of these flags.
#include <Arduino.h>

#if defined(HEXSCAN_XIAO)
// Seeed Studio XIAO ESP32C5. Link: D6 = GPIO11 (TX), D7 = GPIO12 (RX).
constexpr const char *BoardName="XIAO-ESP32C5";
constexpr const char *BoardLabel="XIAO ESP32C5";
constexpr int LinkTx=11, LinkRx=12;
constexpr int LedPin=27;                     // user LED
#define HEXSCAN_GPS 1
constexpr int GpsA=23, GpsB=24;              // D4 and D5: GPS TX on either one

#elif defined(HEXSCAN_DEVKIT)
// Espressif ESP32-C5-DevKitC-1. Link: J3 GPIO4 (TX), GPIO5 (RX).
// GPIO11/12 go to the on-board USB-UART bridge, so the link stays off them.
constexpr const char *BoardName="ESP32-C5-DevKitC-1";
constexpr const char *BoardLabel="ESP32-C5-DevKitC-1";
constexpr int LinkTx=4, LinkRx=5;
constexpr int RgbPin=27;                     // WS2812 RGB LED
#define HEXSCAN_GPS 1
constexpr int GpsA=23, GpsB=24;              // J3 on v1.2 boards: GPS TX on either one

#elif defined(HEXSCAN_TDONGLE)
// LilyGO T-Dongle-C5. Plugs into a USB-A host port; UART pads TX 11, RX 12.
constexpr const char *BoardName="T-Dongle-C5";
constexpr const char *BoardLabel="LilyGO T-Dongle-C5";
constexpr int LinkTx=11, LinkRx=12;
constexpr int LedClock=4, LedData=5;         // APA102
constexpr int ButtonPin=28;                  // BOOT
namespace lcd {
constexpr int Mosi=2, Sck=6, Miso=7, Cs=10, Dc=3, Rst=1, Backlight=0;  // backlight is active low
}

#else
#error "Build with -DHEXSCAN_XIAO, -DHEXSCAN_DEVKIT or -DHEXSCAN_TDONGLE"
#endif
