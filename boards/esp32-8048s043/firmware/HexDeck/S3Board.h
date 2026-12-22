#pragma once
// Sunton ESP32-8048S0xxC family: ESP32-S3 (16 MB flash, 8 MB octal PSRAM),
// 800 x 480 RGB panel, GT911 capacitive touch and a microSD slot on SPI.
// Wi-Fi and BLE use the S3's own radio, so no co-processor firmware is needed.
// Build with -DHEXDECK_PANEL=43 (default), 50 or 70 for the 4.3, 5 or 7-inch board.
#ifndef HEXDECK_PANEL
#define HEXDECK_PANEL 43
#endif
#include "S3Geometry.h"
#include "Version.h"
#include <Wire.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_rgb.h>
#include <esp_cache.h>
#include <esp_arduino_version.h>
#if ESP_ARDUINO_VERSION < ESP_ARDUINO_VERSION_VAL(3,3,0)
#error Use Arduino-ESP32 3.3 or newer.
#endif

inline s3::Canvas panel;
constexpr int CardCS=10,CardClock=16000000;
#if HEXDECK_PANEL==43
constexpr char BoardName[]="ESP32-8048S043", Bands[]="2.4 GHz";
#define HEXDECK_TAG "ESP32-S3 4.3\"  /  2.4 GHz + BLE"
#define HEXDECK_LABEL "HEXDECK " HEXDECK_VERSION "  /  ESP32-8048S043  /  Anubis Darkwatch"
#define HEXDECK_OTA "s3"
#elif HEXDECK_PANEL==50
constexpr char BoardName[]="ESP32-8048S050", Bands[]="2.4 GHz";
#define HEXDECK_TAG "ESP32-S3 5.0\"  /  2.4 GHz + BLE"
#define HEXDECK_LABEL "HEXDECK " HEXDECK_VERSION "  /  ESP32-8048S050  /  Anubis Darkwatch"
#define HEXDECK_OTA "s5"
#elif HEXDECK_PANEL==70
constexpr char BoardName[]="ESP32-8048S070", Bands[]="2.4 GHz";
#define HEXDECK_TAG "ESP32-S3 7.0\"  /  2.4 GHz + BLE"
#define HEXDECK_LABEL "HEXDECK " HEXDECK_VERSION "  /  ESP32-8048S070  /  Anubis Darkwatch"
#define HEXDECK_OTA "s7"
#else
#error HEXDECK_PANEL must be 43, 50 or 70
#endif
constexpr char TouchName[]="GT911  /  800 x 480 RGB LCD";
// C5 dual-band scanner link: P3 header GPIO17 / GPIO18 (either way round).
#define HEXDECK_LINK_A 17
#define HEXDECK_LINK_B 18
#define HEXDECK_GPS_HINT "Wire a 3.3 V serial GPS to GPIO17 and GPIO18. TX and RX can go either way round. Then take it where it can see the sky."
namespace s3 {
constexpr int Backlight=2, TouchSDA=19, TouchSCL=20, TouchINT=18, TouchRST=38;
inline uint16_t *fb;
inline esp_lcd_panel_handle_t screen;
inline uint8_t touchAddr=0x5d;
inline unsigned touchMaxX=nativeW, touchMaxY=nativeH;
inline Touch tapState;

inline bool display(){
    esp_lcd_rgb_panel_config_t cfg{};
    cfg.clk_src=LCD_CLK_SRC_DEFAULT;
    auto &t=cfg.timings;
    t.h_res=nativeW; t.v_res=nativeH;
    t.flags.pclk_active_neg=1;
#if HEXDECK_PANEL==70
    t.pclk_hz=12500000;
    t.hsync_pulse_width=30; t.hsync_back_porch=16; t.hsync_front_porch=210;
    t.vsync_pulse_width=13; t.vsync_back_porch=10; t.vsync_front_porch=22;
    t.flags.hsync_idle_low=1; t.flags.vsync_idle_low=1;
#else
    t.pclk_hz=HEXDECK_PANEL==50?16000000:12500000;
    t.hsync_pulse_width=4; t.hsync_back_porch=8; t.hsync_front_porch=8;
    t.vsync_pulse_width=4; t.vsync_back_porch=8; t.vsync_front_porch=8;
#endif
    cfg.data_width=16;
    cfg.bits_per_pixel=16;
    cfg.num_fbs=1;
    // Internal bounce buffers keep the panel fed while the CPU writes PSRAM.
    cfg.bounce_buffer_size_px=nativeW*10;
    cfg.dma_burst_size=64;
    // Data lines 0-4 blue, 5-10 green, 11-15 red.
#if HEXDECK_PANEL==70
    cfg.hsync_gpio_num=39; cfg.vsync_gpio_num=40; cfg.de_gpio_num=41;
    const int data[16]={15,7,6,5,4, 9,46,3,8,16,1, 14,21,47,48,45};
#else
    cfg.hsync_gpio_num=39; cfg.vsync_gpio_num=41; cfg.de_gpio_num=40;
    const int data[16]={8,3,46,9,1, 5,6,7,15,16,4, 45,48,47,21,14};
#endif
    cfg.pclk_gpio_num=42; cfg.disp_gpio_num=-1;
    for(int i=0;i<16;i++)cfg.data_gpio_nums[i]=data[i];
    cfg.flags.fb_in_psram=1;
    if(esp_lcd_new_rgb_panel(&cfg,&screen)!=ESP_OK)return false;
    if(esp_lcd_panel_reset(screen)!=ESP_OK || esp_lcd_panel_init(screen)!=ESP_OK)return false;
    void *out=nullptr;
    if(esp_lcd_rgb_panel_get_frame_buffer(screen,1,&out)!=ESP_OK || !out)return false;
    fb=static_cast<uint16_t*>(out);
    memset(fb,0,nativeW*nativeH*2);
    pinMode(Backlight,OUTPUT);
    digitalWrite(Backlight,HIGH);
    return true;
}
inline void sync(uint16_t *start,size_t bytes){
    esp_cache_msync(start,bytes,ESP_CACHE_MSYNC_FLAG_DIR_C2M|ESP_CACHE_MSYNC_FLAG_UNALIGNED);
}
inline bool readReg(uint16_t reg,uint8_t *dst,size_t len){
    Wire.beginTransmission(touchAddr);
    Wire.write(uint8_t(reg>>8)); Wire.write(uint8_t(reg));
    if(Wire.endTransmission(false)!=0 || Wire.requestFrom(touchAddr,len)!=len)return false;
    return Wire.readBytes(dst,len)==len;
}
inline bool writeReg(uint16_t reg,uint8_t value){
    Wire.beginTransmission(touchAddr);
    Wire.write(uint8_t(reg>>8)); Wire.write(uint8_t(reg)); Wire.write(value);
    return Wire.endTransmission()==0;
}
inline bool probe(){
    uint8_t id[4]{};
    for(uint8_t addr:{0x5d,0x14}){
        touchAddr=addr;
        if(readReg(0x8140,id,4) && id[0]=='9')return true;
    }
    return false;
}
// Hold INT low while RST rises so the GT911 answers at 0x5D.
inline void resetTouch(){
    pinMode(TouchINT,OUTPUT); pinMode(TouchRST,OUTPUT);
    digitalWrite(TouchINT,LOW); digitalWrite(TouchRST,LOW);
    delay(11);
    digitalWrite(TouchRST,HIGH);
    delay(6);
    pinMode(TouchINT,INPUT);
    delay(55);
}
// The board has no RTC. CSV rows keep elapsed seconds and leave the time blank.
inline void clock(char *,size_t){}
}
inline void present(){panel.flush(s3::fb,s3::sync);}
#define HEXDECK_STAGE
inline s3::Stage stage;
inline bool beginPanel(){
    Serial.begin(115200);
    auto *canvas=static_cast<uint16_t*>(ps_malloc(W*H*2));
    if(!canvas || !s3::display()){
        Serial.println("HEXDECK failed to initialize the RGB panel. Check PSRAM (OPI) and board selection.");return false;
    }
    panel.begin(canvas);
    stage.source=&panel; stage.fb=s3::fb; stage.sync=s3::sync;
    stage.period=HEXDECK_PANEL==43?33:HEXDECK_PANEL==50?26:45;   // one panel refresh
    SPI.begin(12,13,11,CardCS);
    return true;
}
inline bool beginTouch(){
    using namespace s3;
    if(!Wire.begin(TouchSDA,TouchSCL,400000))return false;
    Wire.setTimeOut(40);
    if(!probe()){ resetTouch(); if(!probe()){ Serial.println("GT911 missing");return false; } }
    uint8_t cfg[4];
    if(readReg(0x8048,cfg,4)){
        unsigned x=cfg[0]|(cfg[1]<<8), y=cfg[2]|(cfg[3]<<8);
        // Some panels ship with a 480 x 272 touch configuration. Use what it reports.
        if(x>=100 && x<=4096 && y>=100 && y<=4096){ touchMaxX=x; touchMaxY=y; }
    }
    Serial.printf("GT911 ready at 0x%02x, %u x %u\n",touchAddr,touchMaxX,touchMaxY);
    return true;
}
inline bool readTouch(int &x,int &y){
    using namespace s3;
    uint8_t data[9];
    if(!readReg(0x814e,data,sizeof(data)))return false;
    if(data[0]&0x80)writeReg(0x814e,0);
    return tapState.parse(data[0],data+1,touchMaxX,touchMaxY,x,y);
}
