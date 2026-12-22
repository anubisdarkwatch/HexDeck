#pragma once
#include "Version.h"
// ESP32-2432S028R "Cheap Yellow Display": original ESP32 (4 MB flash, no PSRAM),
// 2.8-inch 320 x 240 ILI9341 on HSPI, XPT2046 resistive touch on its own pins
// and a microSD slot on VSPI. Build flags for panel variants:
//   -DHEXDECK_CYD_ST7789   two-USB boards that use an ST7789 controller
//   -DHEXDECK_CYD_INVERT   panels that show inverted colours
//   -DHEXDECK_CYD_FLIP     touch that reads mirrored on both axes
// -DHEXDECK_CYD_32 builds for the 3.2-inch ESP32-2432S032 instead: ST7789 IPS
// panel (SPI mode 3, backlight 27). Its touch controller differs between
// batches, so it is found at boot: GT911, CST816/CST820 or FT6x36 capacitive
// on I2C 33/32 (reset 25), else XPT2046 resistive sharing the panel's SPI bus.
#include <LovyanGFX.hpp>
#ifdef HEXDECK_CYD_32
#include <Wire.h>
#define HEXDECK_CYD_ST7789
#endif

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
#ifdef HEXDECK_CYD_32
        b.spi_host=HSPI_HOST; b.spi_mode=3;
#else
        b.spi_host=HSPI_HOST; b.spi_mode=0;
#endif
        b.freq_write=40000000; b.freq_read=16000000;
        b.spi_3wire=false; b.use_lock=true; b.dma_channel=SPI_DMA_CH_AUTO;
        b.pin_sclk=14; b.pin_mosi=13; b.pin_miso=12; b.pin_dc=2;
        bus.config(b); lcd.setBus(&bus);
        auto p=lcd.config();
        p.pin_cs=15; p.pin_rst=-1; p.pin_busy=-1;
        p.panel_width=240; p.panel_height=320;
        p.readable=true; p.bus_shared=false;
#ifdef HEXDECK_CYD_32
        p.invert=true;   // IPS ST7789 panels need colour inversion on
#endif
#ifdef HEXDECK_CYD_INVERT
        p.invert=!p.invert;
#endif
        lcd.config(p);
        auto l=light.config();
#ifdef HEXDECK_CYD_32
        l.pin_bl=27;
#else
        l.pin_bl=21;
#endif
        l.invert=false; l.freq=12000; l.pwm_channel=7;
        light.config(l); lcd.setLight(&light);
        setPanel(&lcd);
    }
};
inline CydPanel panel;
constexpr int CardCS=5,CardClock=20000000;
#ifdef HEXDECK_CYD_32
constexpr char BoardName[]="ESP32-2432S032", Bands[]="2.4 GHz";
namespace board { inline char touchName[48]="No touch controller found"; }
inline const char *TouchName=board::touchName;
#define HEXDECK_LABEL "HEXDECK Lite " HEXDECK_VERSION "  /  CYD 3.2\""
// C5 dual-band scanner link: P3 header, TX GPIO22, RX GPIO35 (input only).
#define HEXDECK_LINK_A 22
#define HEXDECK_LINK_B 35
#define HEXDECK_LINK_FIXED 1
#define HEXDECK_GPS_HINT "Wire the TX pin of a 3.3 V serial GPS to GPIO35 on P3. Then take it where it can see the sky."
#else
constexpr char BoardName[]="ESP32-2432S028R", Bands[]="2.4 GHz";
constexpr char TouchName[]="XPT2046  /  320 x 240 ILI9341";
#define HEXDECK_LABEL "HEXDECK Lite " HEXDECK_VERSION "  /  CYD 2.8\""
// C5 dual-band scanner link: CN1 header GPIO22 / GPIO27 (either way round).
#define HEXDECK_LINK_A 22
#define HEXDECK_LINK_B 27
#define HEXDECK_GPS_HINT "Wire a 3.3 V serial GPS to GPIO22 and GPIO27 on CN1. TX and RX can go either way round. Then take it where it can see the sky."
#endif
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
#ifdef HEXDECK_CYD_32
namespace board {
constexpr int TouchSDA=33, TouchSCL=32, TouchRST=25, TouchINT=21;
enum class Chip : uint8_t { None, GT911, CST8xx, FT6x36, XPT2046 };
inline Chip chip=Chip::None;
inline uint8_t address=0;
inline int spanX=240, spanY=320;   // the controller's own axis ranges
inline uint32_t polled=0;
inline lgfx::Touch_XPT2046 resistive;
inline bool readRegs(uint16_t reg,bool wide,uint8_t *out,size_t n) {
    Wire.beginTransmission(address);
    if (wide) Wire.write(uint8_t(reg>>8));
    Wire.write(uint8_t(reg));
    if (Wire.endTransmission(false)!=0) return false;
    if (Wire.requestFrom(address,uint8_t(n))!=n) return false;
    for (size_t i=0;i<n;++i) out[i]=Wire.read();
    return true;
}
inline bool writeReg(uint16_t reg,bool wide,uint8_t value) {
    Wire.beginTransmission(address);
    if (wide) Wire.write(uint8_t(reg>>8));
    Wire.write(uint8_t(reg)); Wire.write(value);
    return Wire.endTransmission()==0;
}
inline bool answers(uint8_t a) { Wire.beginTransmission(a); return Wire.endTransmission()==0; }
// Reset with INT held low so a GT911 takes address 0x5D, then give the chip
// the 50+ ms it needs before it answers on I2C.
inline void resetController() {
    pinMode(TouchINT,OUTPUT); digitalWrite(TouchINT,LOW);
    pinMode(TouchRST,OUTPUT); digitalWrite(TouchRST,LOW);
    delay(12);
    digitalWrite(TouchRST,HIGH);
    delay(8);
    pinMode(TouchINT,INPUT);
    delay(60);
}
inline bool findCapacitive() {
    Wire.begin(TouchSDA,TouchSCL,400000);
    Wire.setTimeOut(20);
    for (int attempt=0;attempt<12;++attempt) {
        for (uint8_t a:{0x5D,0x14,0x15,0x38}) {
            if (!answers(a)) continue;
            address=a;
            if (a==0x5D || a==0x14) {
                chip=Chip::GT911;
                uint8_t r[4];
                if (readRegs(0x8048,true,r,4)) {
                    int x=r[0]|(r[1]<<8), y=r[2]|(r[3]<<8);
                    if (x>=100 && x<=4096 && y>=100 && y<=4096) { spanX=x; spanY=y; }
                }
                writeReg(0x814E,true,0);
                snprintf(touchName,sizeof(touchName),"GT911 at 0x%02X  /  ST7789 IPS",a);
            } else if (a==0x15) {
                chip=Chip::CST8xx;
                writeReg(0xFE,false,1);   // keep it from sleeping between touches
                snprintf(touchName,sizeof(touchName),"CST816/CST820  /  ST7789 IPS");
            } else {
                chip=Chip::FT6x36;
                snprintf(touchName,sizeof(touchName),"FT6x36  /  ST7789 IPS");
            }
            return true;
        }
        delay(25);
    }
    Wire.end();
    return false;
}
// The resistive model shares the panel's SPI bus: touch CS 33, pen IRQ 36.
inline bool useResistive() {
    auto t=resistive.config();
    t.spi_host=HSPI_HOST; t.freq=1000000; t.bus_shared=true;
    t.pin_sclk=14; t.pin_mosi=13; t.pin_miso=12; t.pin_cs=33; t.pin_int=36;
    t.x_min=300; t.x_max=3900; t.y_min=200; t.y_max=3900; t.offset_rotation=0;
    resistive.config(t);
    panel.getPanel()->setTouch(&resistive);
    if (!panel.getPanel()->initTouch()) return false;
    chip=Chip::XPT2046;
    snprintf(touchName,sizeof(touchName),"XPT2046 (resistive)  /  ST7789 IPS");
    return true;
}
// -1: no new report yet, 0: no finger, 1: finger at (nx, ny) in controller units.
inline int point(int &nx,int &ny) {
    uint8_t r[5];
    if (chip==Chip::GT911) {
        uint8_t status;
        if (!readRegs(0x814E,true,&status,1) || !(status&0x80)) return -1;
        int count=status&0x0F;
        bool ok=count>0 && readRegs(0x8150,true,r,4);
        writeReg(0x814E,true,0);
        if (!ok) return count>0?-1:0;
        nx=r[0]|(r[1]<<8); ny=r[2]|(r[3]<<8);
        return 1;
    }
    // CST8xx and FT6x36 share the FocalTech layout from register 0x02.
    if (!readRegs(0x02,false,r,5)) return chip==Chip::CST8xx?0:-1;
    if ((r[0]&0x0F)==0) return 0;
    nx=((r[1]&0x0F)<<8)|r[2]; ny=((r[3]&0x0F)<<8)|r[4];
    return 1;
}
inline void showChip() {
    panel.setFont(&fonts::Font0);
    panel.setTextDatum(textdatum_t::bottom_left);
    panel.setTextColor(chip==Chip::None?panel.color565(220,60,60):panel.color565(150,120,70),panel.color565(0,0,0));
    char text[64];
    snprintf(text,sizeof(text),"Touch: %s",chip==Chip::None?"not found":touchName);
    panel.drawString(text,4,H-3);
}
}
inline bool beginTouch() {
    using namespace board;
    resetController();
    bool found=findCapacitive() || useResistive();
    showChip();
    Serial.begin(115200);
    Serial.printf("HEXDECK touch: %s\n",found?touchName:"none found");
    return found;
}
// Capacitive controllers are polled every 10 ms and mapped from their portrait
// axes to the landscape screen the way LovyanGFX turns the panel (rotation 1).
// One tap per press.
inline bool readTouch(int &x,int &y) {
    using namespace board;
    bool down;
    if (chip==Chip::XPT2046) {
        int32_t tx,ty;
        down=panel.getTouch(&tx,&ty)>0;
        x=tx; y=ty;
    } else {
        if (millis()-polled<10) return false;
        polled=millis();
        int nx,ny,state=point(nx,ny);
        if (state<0) return false;
        down=state==1;
        if (down) {
            if (spanX<=spanY) { x=ny*W/spanY; y=(H-1)-nx*H/spanX; }
            else { x=nx*W/spanX; y=ny*H/spanY; }
        }
    }
    if (!down) { held=false; return false; }
    if (held) return false;
    held=true;
    x=std::clamp(x,0,W-1); y=std::clamp(y,0,H-1);
#ifdef HEXDECK_CYD_FLIP
    x=W-1-x; y=H-1-y;
#endif
    return true;
}
#else
inline bool beginTouch() {
    using namespace board;
    pinMode(TouchCLK,OUTPUT); pinMode(TouchMOSI,OUTPUT); pinMode(TouchCS,OUTPUT);
    pinMode(TouchMISO,INPUT); pinMode(TouchIRQ,INPUT);
    digitalWrite(TouchCS,HIGH); digitalWrite(TouchCLK,LOW);
    int x,y;
    raw(x,y);
    return true;
}
// One tap per press. The usual CYD calibration (raw X 200-3700, Y 240-3800)
// is for TFT_eSPI's landscape; LovyanGFX's rotation 1 is turned 180 degrees
// from it, so both axes run the other way (confirmed on an ESP32-2432S028R).
inline bool readTouch(int &x,int &y) {
    using namespace board;
    int rx,ry;
    bool down=digitalRead(TouchIRQ)==LOW && raw(rx,ry);
    if (!down) { held=false; return false; }
    if (held) return false;
    held=true;
    x=std::clamp(int(map(rx,200,3700,W-1,0)),0,W-1);
    y=std::clamp(int(map(ry,240,3800,H-1,0)),0,H-1);
#ifdef HEXDECK_CYD_FLIP
    x=W-1-x; y=H-1-y;
#endif
    return true;
}
#endif
inline void present() {}
