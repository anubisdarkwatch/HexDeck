#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <Preferences.h>
#include <algorithm>
#include <string>
// HEXDECK Lite: 320 x 240 panels. The board is chosen by the Arduino board.
constexpr int W=320,H=240;
#if defined(ARDUINO_M5STACK_CORE2) || defined(ARDUINO_M5STACK_CORES3)
#include "M5Board.h"
#elif CONFIG_IDF_TARGET_ESP32
#include "CydBoard.h"
#else
#error Select ESP32 Dev Module (CYD), M5Stack Core2 or M5Stack CoreS3
#endif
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
// Hit regions stay in main.cpp's 800 x 480 logical space; drawing is at panel size.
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
        int r=7;
        panel.drawCircle(px(x),py(y),r,red);
        panel.drawFastHLine(px(x)-r-3,py(y),2*r+7,red);
        panel.drawFastVLine(px(x),py(y)-r-3,2*r+7,red);
    }
};
