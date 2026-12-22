#pragma once
#include "LilyGeometry.h"
#include "Version.h"
#include <Wire.h>
#include <esp_lcd_mipi_dsi.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_cache.h>
#include <esp_ldo_regulator.h>
#include <esp_hosted_os_abstraction.h>
#include <esp_arduino_version.h>
#if ESP_ARDUINO_VERSION != ESP_ARDUINO_VERSION_VAL(3,3,13)
#error Use Arduino-ESP32 3.3.13 for the ESP-Hosted GPIO callback ABI.
#endif

inline lily::Canvas panel;
// The two P4 silicon generations need different builds.
#ifdef CONFIG_ESP32P4_SELECTS_REV_LESS_V3
#define HEXDECK_OTA "lily-prev3"
#else
#define HEXDECK_OTA "lily-v3"
#endif
constexpr int CardCS=42,CardClock=16000000;
constexpr char BoardName[]="T-Display-P4 AMOLED", Bands[]="2.4 GHz";
// The on-board L76K GPS uses the add-on UART. No free header is left for a C5 scanner.
#define HEXDECK_LINK_A 23
#define HEXDECK_LINK_B 22
#define HEXDECK_LINK_FIXED 1
#define HEXDECK_NO_C5 1
#define HEXDECK_GPS_HINT "The built-in GPS has not answered yet. Give it a few seconds, with the GPS antenna connected and a view of the sky."
constexpr char TouchName[]="GT9895  /  1232 x 568 AMOLED";
namespace lily {
inline uint16_t *fb;
inline uint8_t touchAddr=0x5d;
inline uint32_t reports;
inline Touch tapState;
inline esp_lcd_dsi_bus_handle_t bus;
inline esp_lcd_panel_io_handle_t io;
inline esp_lcd_panel_handle_t screen;
inline esp_ldo_channel_handle_t dphy;
inline bool write8(uint8_t device,uint8_t reg,uint8_t value){
    Wire.beginTransmission(device);
    Wire.write(reg); Wire.write(value);
    return Wire.endTransmission()==0;
}
inline bool readBytes(uint8_t device,uint32_t reg,int bytes,uint8_t *dst,size_t len){
    Wire.beginTransmission(device);
    for(int i=bytes-1;i>=0;--i)Wire.write(uint8_t(reg>>(i*8)));
    if(Wire.endTransmission(false)!=0 || Wire.requestFrom(device,len)!=len)return false;
    return Wire.readBytes(dst,len)==len;
}
// GPIO54 is the Arduino peripheral-manager token. The C6 enable line is on
// XL9535 port 1, bit 4. Route only that signal through the I2C expander.
inline constexpr unsigned resetToken=54;
inline decltype(g_hosted_osi_funcs._h_write_gpio) nativeWrite;
inline decltype(g_hosted_osi_funcs._h_config_gpio) nativeConfig;
inline uint8_t port1;
inline int configure(void *port,uint32_t pin,uint32_t mode){
    return pin==resetToken ? 0 : nativeConfig(port,pin,mode);
}
inline int drive(void *port,uint32_t pin,uint32_t level){
    if(pin!=resetToken)return nativeWrite(port,pin,level);
    return write8(0x20,3,port1 | (level?0x10:0)) ? 0 : -1;
}
inline bool power(){
    if(!Wire.begin(7,8,400000))return false;
    Wire.setTimeOut(40);
    uint8_t state[2],cfg[2];
    if(!readBytes(0x20,2,1,state,2) || !readBytes(0x20,6,1,cfg,2))return false;
    // P00 (3V3) and P15 (card) are active low. Select the internal antenna,
    // keep Ethernet and C6 in reset, wake the GPS (P11) and preserve unrelated outputs.
    uint8_t port0=(state[0]&~0x2f)|0x02;
    port1=(state[1]&~0x31)|0x03;
    if(!write8(0x20,2,port0) || !write8(0x20,3,port1) ||
       !write8(0x20,6,(cfg[0]&~0x2f)|0x10) || !write8(0x20,7,(cfg[1]&~0x33)|0x0c))return false;
    delay(30);
    if(!write8(0x20,2,port0|4))return false;
    delay(120);
    if(!write8(0x20,2,port0|12))return false;
    delay(110);
    nativeWrite=g_hosted_osi_funcs._h_write_gpio;
    nativeConfig=g_hosted_osi_funcs._h_config_gpio;
    g_hosted_osi_funcs._h_write_gpio=drive;
    g_hosted_osi_funcs._h_config_gpio=configure;
    return true;
}
inline bool command(uint8_t reg,std::initializer_list<uint8_t> data={}){
    return esp_lcd_panel_io_tx_param(io,reg,data.begin(),data.size())==ESP_OK;
}
inline void sync(uint16_t *start,size_t bytes){
    esp_cache_msync(start,bytes,ESP_CACHE_MSYNC_FLAG_DIR_C2M|ESP_CACHE_MSYNC_FLAG_UNALIGNED);
}
inline bool display(){
    esp_ldo_channel_config_t ldo{};
    ldo.chan_id=3;ldo.voltage_mv=2500;
    if(esp_ldo_acquire_channel(&ldo,&dphy)!=ESP_OK)return false;
    esp_lcd_dsi_bus_config_t dsi{};
    dsi.num_data_lanes=2;dsi.phy_clk_src=MIPI_DSI_PHY_CLK_SRC_DEFAULT;
    dsi.lane_bit_rate_mbps=1000;
    if(esp_lcd_new_dsi_bus(&dsi,&bus)!=ESP_OK)return false;
    esp_lcd_dbi_io_config_t dbi{};
    dbi.lcd_cmd_bits=8;dbi.lcd_param_bits=8;
    if(esp_lcd_new_panel_io_dbi(bus,&dbi,&io)!=ESP_OK)return false;
    esp_lcd_dpi_panel_config_t dpi{};
    dpi.dpi_clk_src=MIPI_DSI_DPI_CLK_SRC_DEFAULT;
    dpi.dpi_clock_freq_mhz=60;
    dpi.pixel_format=LCD_COLOR_PIXEL_FORMAT_RGB565;
    dpi.in_color_format=dpi.out_color_format=LCD_COLOR_FMT_RGB565;
    dpi.num_fbs=1;
    auto &t=dpi.video_timing;
    t.h_size=nativeW;t.v_size=nativeH;
    t.hsync_pulse_width=50;t.hsync_back_porch=150;t.hsync_front_porch=50;
    t.vsync_pulse_width=40;t.vsync_back_porch=120;t.vsync_front_porch=80;
    if(esp_lcd_new_panel_dpi(bus,&dpi,&screen)!=ESP_OK)return false;
    uint8_t id=0;
    if(esp_lcd_panel_io_rx_param(io,0xa1,&id,1)!=ESP_OK || id!=1){
        Serial.printf("Expected RM69A10, read 0x%02x\n",id);return false;
    }
    // RM69A10 DCS window and partial area for the 568 x 1232 glass.
    if(!command(0xfe,{0xfd}) || !command(0x80,{0xfc}) || !command(0xfe,{0}) ||
       !command(0x2a,{0,0,2,55}) || !command(0x2b,{0,0,4,207}) ||
       !command(0x31,{0,3,2,52}) || !command(0x30,{0,0,4,207}) ||
       !command(0x12,{0}) || !command(0x35,{0}) || !command(0x51,{0}) ||
       !command(0x11))return false;
    delay(120);
    if(!command(0x29) || esp_lcd_panel_init(screen)!=ESP_OK)return false;
    void *out=nullptr;
    if(esp_lcd_dpi_panel_get_frame_buffer(screen,1,&out)!=ESP_OK || !out)return false;
    fb=static_cast<uint16_t*>(out);
    memset(fb,0,nativeW*nativeH*2);sync(fb,nativeW*nativeH*2);
    delay(40);
    return command(0x51,{0xa0});
}
inline void clock(char *dst,size_t bytes){
    uint8_t r[7]{};
    if(!readBytes(0x51,2,1,r,7) || (r[0]&128))return;
    auto bcd=[](int a){return (a&15)+10*(a>>4);};
    int yy=bcd(r[6]),mm=bcd(r[5]&31),dd=bcd(r[3]&63);
    int h=bcd(r[2]&63),m=bcd(r[1]&127),s=bcd(r[0]);
    if(yy<24 || yy>99 || mm<1 || mm>12 || dd<1 || dd>31 || h>23 || m>59 || s>59)return;
    snprintf(dst,bytes,"20%02d-%02d-%02d %02d:%02d:%02d",yy,mm,dd,h,m,s);
}
}
inline void present(){panel.flush(lily::fb,lily::sync);}
#define HEXDECK_STAGE
inline lily::Stage stage;
inline bool beginPanel(){
    Serial.begin(115200);
    auto *canvas=static_cast<uint16_t*>(ps_malloc(W*H*2));
    if(!canvas || !lily::power() || !lily::display()){
        Serial.println("HEXDECK failed to initialize AMOLED. Check P4 revision, power and panel.");return false;
    }
    panel.begin(canvas);
    stage.source=&panel; stage.fb=lily::fb; stage.sync=lily::sync;
    // Arduino's P4 peripheral manager supplies VO4 at 3.3 V for GPIO39-48.
    SPI.begin(43,39,44,CardCS);
    return true;
}
inline bool beginTouch(){
    using namespace lily;
    uint8_t info[1024];
    for(uint8_t addr:{0x5d,0x14}){
        if(!readBytes(addr,0x10070,4,info,2))continue;
        size_t n=le16(info);
        if(n<87 || n>sizeof(info))continue;
        size_t i=0;
        while(i<n){
            size_t len=std::min<size_t>(64,n-i);
            if(!readBytes(addr,0x10070+i,4,info+i,len))break;
            i+=len;
        }
        if(i==n && (reports=reportAddress(info,n))!=0){
            touchAddr=addr;
            Serial.printf("GT9895 ready at 0x%02x\n",addr);return true;
        }
    }
    Serial.println("GT9895 missing or invalid configuration");return false;
}
inline bool readTouch(int &x,int &y){
    using namespace lily;
    uint8_t data[18];
    if(!readBytes(touchAddr,reports,4,data,sizeof(data)) || !data[0])return false;
    Wire.beginTransmission(touchAddr);
    for(int i=3;i>=0;i--)Wire.write(uint8_t(reports>>(8*i)));
    Wire.write(uint8_t(0));
    if(Wire.endTransmission()!=0)return false;
    return tapState.parse(data,x,y);
}
