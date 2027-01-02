#pragma once
#include "Version.h"
// M5Stack Core2 (ESP32) and CoreS3 (ESP32-S3): 320 x 240 IPS with capacitive
// touch, a BM8563 RTC and microSD on the LCD's SPI bus.
constexpr int CardCS=4,CardClock=25000000;
constexpr char Bands[]="2.4 GHz";
constexpr char TouchName[]="FT6336  /  320 x 240 IPS";
namespace board { inline bool held=false; }
#if defined(ARDUINO_M5STACK_CORE2)
// The Core2 runs on M5GFX alone. With Wi-Fi and Bluedroid, the original ESP32
// has no IRAM left for M5Unified's LED and audio drivers. M5GFX detects the
// board, powers the LCD through the AXP192 and reads the touch panel itself.
#include <M5GFX.h>
#ifdef BOARD_HAS_PSRAM
#error Build the Core2 with PSRAM disabled: HEXDECK Lite does not use it
#endif
inline M5GFX panel;
constexpr char BoardName[]="M5Stack Core2";
#define HEXDECK_LABEL "HEXDECK Lite " HEXDECK_VERSION "  /  M5Stack Core2"
#define HEXDECK_OTA "core2"
// C5 dual-band scanner link: Port A, G32 / G33 (either way round).
#define HEXDECK_LINK_A 32
#define HEXDECK_LINK_B 33
#define HEXDECK_GPS_HINT "Wire a 3.3 V serial GPS to Port A (G32 and G33). TX and RX can go either way round. Then take it where it can see the sky."
constexpr int CardSCK=18,CardMISO=38,CardMOSI=23;
namespace board {
constexpr int I2CPort=1;      // M5GFX's internal bus: SDA 21, SCL 22
inline void clock(char *dst,size_t bytes) {
    uint8_t r[7]{};
    if (!lgfx::i2c::readRegister(I2CPort,0x51,2,r,7,400000).has_value() || (r[0]&128)) return;
    auto bcd=[](int a){return (a&15)+10*(a>>4);};
    int yy=bcd(r[6]),mm=bcd(r[5]&31),dd=bcd(r[3]&63);
    int h=bcd(r[2]&63),m=bcd(r[1]&127),s=bcd(r[0]&127);
    if (yy<24 || yy>99 || mm<1 || mm>12 || dd<1 || dd>31 || h>23 || m>59 || s>59) return;
    snprintf(dst,bytes,"20%02d-%02d-%02d %02d:%02d:%02d",yy,mm,dd,h,m,s);
}
}
inline bool beginPanel() {
    if (!panel.init()) return false;
    if (panel.width()<panel.height()) panel.setRotation(1);
    panel.setSwapBytes(true);
    panel.setBrightness(160);
    SPI.begin(CardSCK,CardMISO,CardMOSI,CardCS);
    return panel.width()==W && panel.height()==H;
}
inline bool beginTouch() { return panel.touch()!=nullptr; }
inline bool readTouch(int &x,int &y) {
    lgfx::touch_point_t t;
    // The touch area runs below the panel for the three soft buttons.
    bool down=panel.getTouch(&t,1) && t.y<H;
    if (!down) { board::held=false; return false; }
    if (board::held) return false;
    board::held=true;
    x=t.x; y=t.y;
    return true;
}
#else
#include <M5Unified.h>
static auto &panel=M5.Display;
constexpr char BoardName[]="M5Stack CoreS3";
#define HEXDECK_LABEL "HEXDECK Lite " HEXDECK_VERSION "  /  M5Stack CoreS3"
#define HEXDECK_OTA "cores3"
// C5 dual-band scanner link: Port A, G1 / G2 (either way round), with 5 V turned on.
#define HEXDECK_LINK_A 1
#define HEXDECK_LINK_B 2
#define HEXDECK_GPS_HINT "Wire a 3.3 V serial GPS to Port A (G1 and G2). TX and RX can go either way round. Then take it where it can see the sky."
#define HEXDECK_LINK_POWER M5.Power.setExtOutput(true,m5::ext_PA)
constexpr int CardSCK=36,CardMISO=35,CardMOSI=37;
namespace board {
inline void clock(char *dst,size_t bytes) {
    if (!M5.Rtc.isEnabled()) return;
    auto now=M5.Rtc.getDateTime();
    const auto &d=now.date;
    const auto &t=now.time;
    if (!d.isValid() || !t.isValid() || d.year<2024 || d.year>2099) return;
    snprintf(dst,bytes,"%04d-%02d-%02d %02d:%02d:%02d",
             d.year,d.month,d.date,t.hours,t.minutes,t.seconds);
}
}
// Beeps in Signal Finder. M5Unified plays them in a task of its own.
#define HEXDECK_TONE(hz,ms) M5.Speaker.tone(hz,ms)
#define HEXDECK_TONE_END M5.Speaker.end()
inline bool beginPanel() {
    M5.begin();
    M5.Speaker.setVolume(110);
    if (panel.width()<panel.height()) panel.setRotation(1);
    panel.setSwapBytes(true);
    panel.setBrightness(160);
    SPI.begin(CardSCK,CardMISO,CardMOSI,CardCS);
    return panel.width()==W && panel.height()==H;
}
inline bool beginTouch() { return M5.Touch.isEnabled(); }
inline bool readTouch(int &x,int &y) {
    M5.update();
    auto t=M5.Touch.getDetail();
    if (!t.wasPressed() || t.y>=H) return false;
    x=t.x; y=t.y;
    return true;
}
#endif
inline void present() {}
