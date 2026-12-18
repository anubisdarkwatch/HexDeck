#pragma once
// ESP32-2432S028R "Cheap Yellow Display": original ESP32 (4 MB flash, no PSRAM),
// 2.8-inch 320 x 240 ILI9341 on HSPI, XPT2046 resistive touch on its own pins
// and a microSD slot on VSPI. Build flags for panel variants:
//   -DHEXDECK_CYD_ST7789   two-USB boards that use an ST7789 controller
//   -DHEXDECK_CYD_INVERT   panels that show inverted colours
//   -DHEXDECK_CYD_FLIP     touch that reads mirrored on both axes
#include <LovyanGFX.hpp>

class CydPanel : public lgfx::LGFX_Device {
#ifdef HEXDECK_CYD_ST7789
    lgfx::Panel_ST7789 lcd;
#else
    lgfx::Panel_ILI9341 lcd;
#endif
    lgfx::Bus_SPI bus;
    lgfx::Light_PWM light;
public:
    CydPanel() {
        auto b=bus.config();
        b.spi_host=HSPI_HOST; b.spi_mode=0;
        b.freq_write=40000000; b.freq_read=16000000;
        b.spi_3wire=false; b.use_lock=true; b.dma_channel=SPI_DMA_CH_AUTO;
        b.pin_sclk=14; b.pin_mosi=13; b.pin_miso=12; b.pin_dc=2;
        bus.config(b); lcd.setBus(&bus);
        auto p=lcd.config();
        p.pin_cs=15; p.pin_rst=-1; p.pin_busy=-1;
        p.panel_width=240; p.panel_height=320;
        p.readable=true; p.bus_shared=false;
#ifdef HEXDECK_CYD_INVERT
        p.invert=true;
#endif
        lcd.config(p);
        auto l=light.config();
        l.pin_bl=21; l.invert=false; l.freq=12000; l.pwm_channel=7;
        light.config(l); lcd.setLight(&light);
        setPanel(&lcd);
    }
};
inline CydPanel panel;
constexpr int CardCS=5,CardClock=20000000;
constexpr char BoardName[]="ESP32-2432S028R", Bands[]="2.4 GHz";
constexpr char TouchName[]="XPT2046  /  320 x 240 ILI9341";
#define HEXDECK_LABEL "HEXDECK Lite 1.0.0  /  CYD 2.8\""
namespace board {
// The touch controller has its own pins, so it is read with a small bit-banged
// SPI and never competes with the microSD card on VSPI.
constexpr int TouchCLK=25, TouchMOSI=32, TouchMISO=39, TouchCS=33, TouchIRQ=36;
inline bool held=false;
inline uint16_t transfer(uint8_t out) {
    uint16_t in=0;
    for (int bit=7;bit>=0;--bit) {
        digitalWrite(TouchMOSI,(out>>bit)&1);
        digitalWrite(TouchCLK,HIGH);
        in=(in<<1)|digitalRead(TouchMISO);
        digitalWrite(TouchCLK,LOW);
    }
    return in;
}
inline int sample(uint8_t command) {
    transfer(command);
    int v=(transfer(0)<<8)|transfer(0);
    return v>>3;
}
inline bool raw(int &x,int &y) {
    digitalWrite(TouchCS,LOW);
    int z=sample(0xB1)+4095-sample(0xC1);
    long sx=0,sy=0;
    for (int i=0;i<4;++i) { sx+=sample(0x91); sy+=sample(0xD1); }
    sample(0xD0); // power down between reads
    digitalWrite(TouchCS,HIGH);
    x=sx/4; y=sy/4;
    return z>500;
}
inline void clock(char *,size_t) {} // no RTC on the CYD
}
inline bool beginPanel() {
    if (!panel.init()) return false;
    panel.setRotation(1);
    panel.setSwapBytes(true);
    panel.setBrightness(200);
    SPI.begin(18,19,23,CardCS);
    return panel.width()==W && panel.height()==H;
}
inline bool beginTouch() {
    using namespace board;
    pinMode(TouchCLK,OUTPUT); pinMode(TouchMOSI,OUTPUT); pinMode(TouchCS,OUTPUT);
    pinMode(TouchMISO,INPUT); pinMode(TouchIRQ,INPUT);
    digitalWrite(TouchCS,HIGH); digitalWrite(TouchCLK,LOW);
    int x,y;
    raw(x,y);
    return true;
}
// One tap per press, mapped from the usual CYD calibration (landscape).
inline bool readTouch(int &x,int &y) {
    using namespace board;
    int rx,ry;
    bool down=digitalRead(TouchIRQ)==LOW && raw(rx,ry);
    if (!down) { held=false; return false; }
    if (held) return false;
    held=true;
    x=std::clamp(int(map(rx,200,3700,0,W-1)),0,W-1);
    y=std::clamp(int(map(ry,240,3800,0,H-1)),0,H-1);
#ifdef HEXDECK_CYD_FLIP
    x=W-1-x; y=H-1-y;
#endif
    return true;
}
inline void present() {}
