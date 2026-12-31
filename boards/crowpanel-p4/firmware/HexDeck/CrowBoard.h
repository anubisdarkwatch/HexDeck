#pragma once
// Elecrow CrowPanel Advanced 5" (ESP32-P4, 16 MB flash, 32 MB PSRAM), hardware
// V1.0, V1.2 and V2.0: an 800 x 480 RGB panel, GT911 capacitive touch, a microSD
// slot, and an ESP32-C6 on SDIO for Wi-Fi and BLE through ESP-Hosted.
#include "S3Geometry.h"
#include "Version.h"
#include <Wire.h>
#include <FS.h>
#include <vfs_api.h>
#include <esp_vfs_fat.h>
#include <driver/sdmmc_host.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_rgb.h>
#include <esp_cache.h>
#include <esp_arduino_version.h>
#if ESP_ARDUINO_VERSION < ESP_ARDUINO_VERSION_VAL(3,3,0)
#error Use Arduino-ESP32 3.3 or newer.
#endif

inline s3::Canvas panel;
// The two P4 silicon generations need different builds: V1.x boards have the
// first one, V2.0 boards the second.
#ifdef CONFIG_ESP32P4_SELECTS_REV_LESS_V3
#define HEXDECK_OTA "crow-prev3"
#else
#define HEXDECK_OTA "crow-v3"
#endif
constexpr char BoardName[]="CrowPanel 5 P4", Bands[]="2.4 GHz";
#define HEXDECK_TAG "CROWPANEL 5  /  2.4 GHz + BLE"
#define HEXDECK_LABEL "HEXDECK " HEXDECK_VERSION "  /  CrowPanel Advanced 5  /  Anubis Darkwatch"
constexpr char TouchName[]="GT911  /  800 x 480 RGB LCD";
// UART1-OUT connector, for a C5 scanner or a GPS. The UART/SPI switch must be on UART.
#define HEXDECK_LINK_A 47
#define HEXDECK_LINK_B 48
// Wireless module slot, for the ESP32-H2 module. The switch does not affect it.
#define HEXDECK_SLOT_A 31
#define HEXDECK_SLOT_B 32
// Bluetooth, for a C5 scanner on any USB charger.
#define HEXDECK_LINK_AIR
// The screen in a browser, see WebUi.h.
#define HEXDECK_WEB
// The Wi-Fi chip has firmware of its own that this board can update.
#define HEXDECK_C6
#define HEXDECK_GPS_HINT crow::gpsHint()

namespace crow {
using namespace s3;
constexpr int I2cSDA=45, I2cSCL=46, TouchINT=42, TouchRST=36;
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
    t.pclk_hz=18000000;
    t.hsync_pulse_width=4; t.hsync_back_porch=8; t.hsync_front_porch=8;
    t.vsync_pulse_width=4; t.vsync_back_porch=16; t.vsync_front_porch=16;
    t.flags.pclk_active_neg=1;
    cfg.data_width=16;
    cfg.bits_per_pixel=16;
    cfg.num_fbs=1;
    // The P4 feeds the panel straight from PSRAM, which also keeps the picture
    // steady while flash is written. Bounce buffers would need the cache then.
    cfg.dma_burst_size=64;
    cfg.hsync_gpio_num=40; cfg.vsync_gpio_num=41; cfg.de_gpio_num=2;
    cfg.pclk_gpio_num=3; cfg.disp_gpio_num=-1;
    // Data lines 0-4 blue, 5-10 green, 11-15 red.
    const int data[16]={8,7,6,5,4, 14,13,12,11,10,9, 19,18,17,16,15};
    for(int i=0;i<16;i++)cfg.data_gpio_nums[i]=data[i];
    cfg.flags.fb_in_psram=1;
    if(esp_lcd_new_rgb_panel(&cfg,&screen)!=ESP_OK)return false;
    if(esp_lcd_panel_reset(screen)!=ESP_OK || esp_lcd_panel_init(screen)!=ESP_OK)return false;
    void *out=nullptr;
    if(esp_lcd_rgb_panel_get_frame_buffer(screen,1,&out)!=ESP_OK || !out)return false;
    fb=static_cast<uint16_t*>(out);
    return true;
}
inline void sync(uint16_t *start,size_t bytes){
    esp_cache_msync(start,bytes,ESP_CACHE_MSYNC_FLAG_DIR_C2M|ESP_CACHE_MSYNC_FLAG_UNALIGNED);
}

// ---- STC8 helper chip: backlight, amplifier and the UART/SPI switch ----
namespace helper {
constexpr uint8_t Address=0x2F, Input=0x10, Output=0x18, Brightness=0x20;
constexpr uint8_t Amplifier=2, BacklightPower=3;
inline bool write(uint8_t reg,uint8_t value){
    Wire.beginTransmission(Address);
    Wire.write(reg); Wire.write(value);
    return Wire.endTransmission()==0;
}
inline int read(uint8_t reg){
    Wire.beginTransmission(Address);
    Wire.write(reg);
    if(Wire.endTransmission()!=0 || Wire.requestFrom(Address,uint8_t(1))!=1)return -1;
    return Wire.read();
}
// It starts together with the P4 and may need a moment.
inline bool backlight(){
    for(int i=0;i<30;i++,delay(20))
        if(write(Output+BacklightPower,1) && write(Brightness,100))return true;
    return false;
}
}
inline const char *gpsHint(){
    if(helper::read(helper::Input)==1)
        return "The UART / SPI switch on the board is set to SPI, which turns the UART1-OUT connector off. Set it to UART and plug a 3.3 V serial GPS in there.";
    return "Plug a 3.3 V serial GPS into the UART1-OUT connector. TX and RX can go either way round. Then take it where it can see the sky.";
}

// ---- microSD ----
// The slot has one data line and no chip select, so it needs the SDMMC port.
// The core's SD_MMC pulses GPIO45 as a power switch, which is this board's I2C.
class CardFS : public fs::FS {
    sdmmc_card_t *card=nullptr;
    static constexpr const char *Root="/sdcard";
public:
    CardFS() : fs::FS(fs::FSImplPtr(new VFSImpl())) {}
    bool begin(){
        if(card)return true;
        sdmmc_host_t host=SDMMC_HOST_DEFAULT();
        host.slot=SDMMC_HOST_SLOT_0;           // slot 1 belongs to the C6
        host.flags=SDMMC_HOST_FLAG_1BIT|SDMMC_HOST_FLAG_DEINIT_ARG;
        host.max_freq_khz=10000;
        sdmmc_slot_config_t slot=SDMMC_SLOT_CONFIG_DEFAULT();
        slot.clk=GPIO_NUM_43; slot.cmd=GPIO_NUM_44; slot.d0=GPIO_NUM_39;
        slot.d1=slot.d2=slot.d3=slot.d4=slot.d5=slot.d6=slot.d7=GPIO_NUM_NC;
        slot.width=1; slot.flags=SDMMC_SLOT_FLAG_INTERNAL_PULLUP;
        esp_vfs_fat_sdmmc_mount_config_t mount{};
        mount.max_files=4;
        esp_err_t err=esp_vfs_fat_sdmmc_mount(Root,&host,&slot,&mount,&card);
        if(err!=ESP_OK){ card=nullptr; Serial.printf("microSD: %s\n",esp_err_to_name(err)); return false; }
        _impl->mountpoint(Root);
        return true;
    }
    void end(){
        if(!card)return;
        _impl->mountpoint(nullptr);
        esp_vfs_fat_sdcard_unmount(Root,card);
        card=nullptr;
    }
};
inline CardFS card;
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
#define HEXDECK_CARD crow::card
inline void present(){panel.flush(crow::fb,crow::sync);}
inline const uint16_t *webPixels(int &w,int &h,int &turn){ w=crow::nativeW; h=crow::nativeH; turn=0; return crow::fb; }
#define HEXDECK_STAGE
inline s3::Stage stage;
inline bool beginPanel(){
    Serial.begin(115200);
    auto *canvas=static_cast<uint16_t*>(ps_malloc(W*H*2));
    if(!canvas || !crow::display()){
        Serial.println("HEXDECK failed to initialize the RGB panel. Check PSRAM and board selection.");return false;
    }
    panel.begin(canvas);
    stage.source=&panel; stage.fb=crow::fb; stage.sync=crow::sync;
    stage.period=24;                           // one panel refresh
    stage.clear();
    if(!Wire.begin(crow::I2cSDA,crow::I2cSCL,400000))Serial.println("I2C failed");
    Wire.setTimeOut(40);
    if(!crow::helper::backlight())Serial.println("Backlight controller missing");
    crow::helper::write(crow::helper::Output+crow::helper::Amplifier,0);
    return true;
}
inline bool beginTouch(){
    using namespace crow;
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
    using namespace crow;
    uint8_t data[9];
    if(!readReg(0x814e,data,sizeof(data)))return false;
    if(data[0]&0x80)writeReg(0x814e,0);
    return tapState.parse(data[0],data+1,touchMaxX,touchMaxY,x,y);
}
