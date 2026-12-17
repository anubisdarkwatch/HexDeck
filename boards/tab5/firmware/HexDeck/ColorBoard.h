#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <Preferences.h>
#include <algorithm>
#if !CONFIG_IDF_TARGET_ESP32P4
#error Select the ESP32-P4 M5Stack Tab5 board
#endif
#include <M5Unified.h>
static auto &panel=M5.Display;
constexpr int W=1280,H=720,CardCS=42,CardClock=25000000;
constexpr char BoardName[]="M5Stack Tab5", Bands[]="2.4 GHz";
constexpr char TouchName[]="Tab5 capacitive touch";
inline bool beginPanel() {
    M5.begin();
    if (panel.width()<panel.height()) panel.setRotation(1);
    SPI.begin(43,39,44,CardCS);
    panel.setTextWrap(false);
    panel.setSwapBytes(true);
    return panel.width()==W && panel.height()==H;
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
