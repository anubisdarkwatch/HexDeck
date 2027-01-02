#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <Preferences.h>
#include <algorithm>
#if !CONFIG_IDF_TARGET_ESP32P4
#error Select the ESP32-P4 M5Stack Tab5 board
#endif
#include <M5Unified.h>
#include <lgfx/v1/platforms/esp32p4/Panel_DSI.hpp>
#include "Version.h"
#define HEXDECK_OTA "tab"
static auto &panel=M5.Display;
constexpr int W=1280,H=720,CardCS=42,CardClock=25000000;
constexpr char BoardName[]="M5Stack Tab5", Bands[]="2.4 GHz";
constexpr char TouchName[]="Tab5 capacitive touch";
// C5 dual-band scanner link: the USB-A host port (a T-Dongle-C5 plugs straight in)
// or Port A, G53 / G54 (either way round). Both get 5 V from the IO expander.
#define HEXDECK_LINK_A 53
#define HEXDECK_LINK_B 54
#define HEXDECK_LINK_USB 1
#define HEXDECK_LINK_AIR                 // Bluetooth, for C5 scanners on any USB charger
#define HEXDECK_WEB                      // the screen in a browser, see WebUi.h
#define HEXDECK_GPS_HINT "Wire a 3.3 V serial GPS to Port A (G53 and G54). TX and RX can go either way round. Then take it where it can see the sky."
#define HEXDECK_LINK_POWER M5.Power.setExtOutput(true,(m5::ext_port_mask_t)(m5::ext_PA|m5::ext_USB))
// Beeps in Signal Finder. M5Unified plays them in a task of its own.
#define HEXDECK_TONE(hz,ms) M5.Speaker.tone(hz,ms)
#define HEXDECK_TONE_END M5.Speaker.end()
inline bool beginPanel() {
    M5.begin();
    M5.Speaker.setVolume(110);
    if (panel.width()<panel.height()) panel.setRotation(1);
    SPI.begin(43,39,44,CardCS);
    panel.setTextWrap(false);
    panel.setSwapBytes(true);
    return panel.width()==W && panel.height()==H;
}
// The panel stands upright; turn is the rotation that M5GFX draws with.
inline const uint16_t *webPixels(int &w,int &h,int &turn) {
    w=720; h=1280; turn=panel.getRotation()&3;
    return static_cast<const uint16_t*>(static_cast<lgfx::Panel_DSI*>(panel.getPanel())->config_detail().buffer);
}
inline bool beginTouch() { return M5.Touch.isEnabled(); }
inline bool readTouch(int &x,int &y) {
    M5.update();
    auto t=M5.Touch.getDetail();
    if (!t.wasPressed()) return false;
    x=t.x; y=t.y;
    return true;
}
#include "Darkwatch.h"
using darkwatch::black;
using darkwatch::gold;
using darkwatch::red;
using darkwatch::light;
using darkwatch::sand;
using darkwatch::panelBlack;
using darkwatch::wine;
using darkwatch::ruby;
inline void printAt(int x,int y,const char *s,int scale,uint16_t ink,uint16_t bg=black) {
    const auto &font=scale==2?assets::small:assets::data;
    darkwatch::text(x,y-6,s,font,ink,bg);
}
// Keep logical hit regions in the same coordinate system as the original art.
// Text and primitives are rasterized at panel resolution.
class ColorDisplay {
public:
    static int px(int v) { return v*W/800; }
    static int py(int v) { return v*H/480; }
    void fillScreen(uint16_t c) {panel.fillScreen(c);}
    void fillRect(int x,int y,int w,int h,uint16_t c) {
        panel.fillRect(px(x),py(y),px(x+w)-px(x),py(y+h)-py(y),c);
    }
    void drawRect(int x,int y,int w,int h,uint16_t c) {
        panel.drawRect(px(x),py(y),px(x+w)-px(x),py(y+h)-py(y),c);
    }
    void mark(int x,int y) {
        int r=17;
        panel.drawCircle(px(x),py(y),r,red);
        panel.drawFastHLine(px(x)-r-4,py(y),2*r+9,red);
        panel.drawFastVLine(px(x),py(y)-r-4,2*r+9,red);
    }
};
