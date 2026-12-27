#pragma once
// Seeed Studio reTerminal Sticky: ESP32-S3R8 (32 MB flash, 8 MB octal PSRAM),
// 3.97-inch 800 x 480 e-paper, GT911 touch, three buttons, buzzer, battery gauge,
// clock, temperature sensor and a microSD slot that shares the display's SPI bus.
// Pins and power rules come from Seeed's OSHW-reTerminal-Sticky repository, and
// the panel driver in src/seeed_epaper is theirs (MIT licence).
#include "S3Geometry.h"
#include "Version.h"
#include "Ink.h"
#include "src/seeed_epaper/epaper_panel.h"
#include <Wire.h>
#include <FS.h>
#include <vfs_api.h>
#include <atomic>
#include <driver/gpio.h>
#include <driver/rtc_io.h>
#include <driver/sdspi_host.h>
#include <driver/spi_master.h>
#include <esp_sleep.h>
#include <esp_vfs_fat.h>
#include <esp_arduino_version.h>
#if ESP_ARDUINO_VERSION < ESP_ARDUINO_VERSION_VAL(3,3,0)
#error Use Arduino-ESP32 3.3 or newer.
#endif

#define HEXDECK_INK                    // e-paper: no motion, dots instead of colours
#define HEXDECK_KEYS                   // UP, DOWN and OK buttons
constexpr char BoardName[]="reTerminal Sticky", Bands[]="2.4 GHz";
constexpr char TouchName[]="GT911  /  800 x 480 e-paper";
#define HEXDECK_TAG sticky::tag()
#define HEXDECK_OTA "sticky"
// Every pin is in use and the only serial port belongs to the USB bridge.
#define HEXDECK_NO_C5 1
#define HEXDECK_GPS_HINT "The reTerminal Sticky has no GPS and no free serial port to connect one. The Tab5, Sunton, LILYGO and CrowPanel boards support a GPS."
#define HEXDECK_ALARM() sticky::alarm()

inline ink::Canvas panel;
inline bool night=false, sound=true;   // black paper, beeps
namespace sticky {
constexpr gpio_num_t Ok=GPIO_NUM_4, Up=GPIO_NUM_5, Down=GPIO_NUM_6, Hold=GPIO_NUM_45, Lock=GPIO_NUM_46;
constexpr gpio_num_t ChargeOff=GPIO_NUM_39, External=GPIO_NUM_9, Buzzer=GPIO_NUM_48, MicOn=GPIO_NUM_38;
constexpr gpio_num_t TouchOn=GPIO_NUM_42, TouchReset=GPIO_NUM_41, TouchInt=GPIO_NUM_21;
constexpr gpio_num_t PaperOn=GPIO_NUM_47, PaperCS=GPIO_NUM_15, PaperDC=GPIO_NUM_16, PaperReset=GPIO_NUM_17, PaperBusy=GPIO_NUM_18;
constexpr gpio_num_t CardOn=GPIO_NUM_10, CardSelect=GPIO_NUM_8, CardMissing=GPIO_NUM_11;
constexpr int SCK=13, MOSI=14, MISO=12;
constexpr gpio_num_t held[]={Hold,Lock,PaperOn,TouchOn,TouchReset,MicOn,CardOn,Buzzer};
inline void output(gpio_num_t pin,int level) {
    gpio_set_level(pin,level);           // the level first, so it never dips
    gpio_set_direction(pin,GPIO_MODE_OUTPUT);
    gpio_set_level(pin,level);
}

// ---- clock, battery and temperature on the second I2C bus ----
inline std::atomic<int> warmth{-100};    // degrees Celsius
inline int charge=-1;
inline char shownTag[48]="";
inline bool registers(uint8_t address,uint8_t reg,uint8_t *to,size_t n) {
    Wire1.beginTransmission(address); Wire1.write(reg);
    if (Wire1.endTransmission(false)!=0 || Wire1.requestFrom(address,n)!=n) return false;
    return Wire1.readBytes(to,n)==n;
}
// "YYYY-MM-DD hh:mm:ss" from the PCF8563, or nothing if it has not been set.
inline void clock(char *out,size_t size) {
    if (size) out[0]=0;
    uint8_t t[7];
    if (!registers(0x51,2,t,sizeof(t))) return;
    auto two=[](uint8_t v) { return (v&15)>9 || (v>>4)>9?-1:(v>>4)*10+(v&15); };
    int y=two(t[6]),m=two(t[5]&31),d=two(t[3]&63),h=two(t[2]&63),min=two(t[1]&127),s=two(t[0]&127);
    if ((t[0]&128) || y<24 || m<1 || m>12 || d<1 || d>31 || h<0 || h>23 || min<0 || min>59 || s<0 || s>59) return;
    snprintf(out,size,"20%02d-%02d-%02d %02d:%02d:%02d",y,m,d,h,min,s);
}
inline bool powered() { return gpio_get_level(External); }
inline void measure() {
    uint8_t v[6];
    if (registers(0x55,0x2C,v,2)) { int c=v[0]|v[1]<<8; charge=c<=100?c:-1; }
    Wire1.beginTransmission(0x44); Wire1.write(0xFD);
    if (Wire1.endTransmission()==0) {
        delay(10);
        uint8_t sum=0xff;
        if (Wire1.requestFrom(uint8_t(0x44),size_t(6))==6 && Wire1.readBytes(v,6)==6) {
            for (int i=0;i<2;++i) { sum^=v[i]; for (int k=0;k<8;++k) sum=sum&0x80?sum<<1^0x31:sum<<1; }
            if (sum==v[2]) warmth=int(lroundf(-45+175*(v[0]<<8|v[1])/65535.f));
        }
    }
}
// The line at the top of the menu.
inline const char *tag() {
    char now[24]; clock(now,sizeof(now));
    int n=0; char *s=shownTag; const int room=sizeof(shownTag);
    n+=charge>=0?snprintf(s,room,"%s%d%%",powered()?"USB ":"",charge):snprintf(s,room,"2.4 GHz + BLE");
    if (warmth>-100) n+=snprintf(s+n,room-n," %dC",warmth.load());
    if (now[0]) snprintf(s+n,room-n," %.5s",now+11);
    return s;
}

// ---- e-paper ----
inline seeed_epaper_panel_handle_t paper;
inline bool greyThenIdle=false;          // SSD1677 powers down by itself after grey
inline uint16_t *fb;
inline uint8_t *next, *shown, *turned;   // next picture, last one sent, rotated copy
inline TaskHandle_t printer;
inline std::atomic<bool> busy{false}, urgent{false}, failed{false};
enum Job : uint32_t { Quick=1, Clean, Grey };
inline ink::Pace pace;
inline bool stale=false, turnPage=false, greyNext=true, unsettled=false;
inline uint32_t printedAt=0, touchedAt=0;
inline unsigned gap=3000;
struct Frame { int x,y,w,h; bool operator==(const Frame &o) const { return x==o.x && y==o.y && w==o.w && h==o.h; } };
inline Frame frame{}, framed{};
inline void ring(int x,int y,int w,int h) { frame={x,y,w,h}; }

// A refresh takes from a third of a second to a few seconds. It runs in its own
// task, so touch and the radios carry on.
inline void work(void *) {
    bool rested=true;
    int told=-100;
    for (;;) {
        uint32_t job=0;
        if (!xTaskNotifyWait(0,UINT32_MAX,&job,pdMS_TO_TICKS(rested?60000:1500))) {
            if (!rested && !busy.exchange(true)) {
                if (!greyThenIdle && seeed_epaper_panel_standby(paper)!=ESP_OK) pace.mustClean=true;
                rested=true; busy=false;
            }
            continue;
        }
        if (int t=warmth;t>-100 && t!=told) { seeed_epaper_panel_set_external_temperature(paper,t); told=t; }
        const seeed_epaper_area_t all={0,0,ink::nativeW,ink::nativeH};
        esp_err_t err;
        if (job==Grey) {
            err=seeed_epaper_panel_write_bitmap_gray4(paper,&all,turned,ink::Stride*2);
            if (err==ESP_OK) err=seeed_epaper_panel_commit(paper,&all,SEEED_EPAPER_REFRESH_GRAY4);
        } else err=seeed_epaper_panel_refresh_area(paper,&all,turned,ink::Stride,SEEED_EPAPER_PIXEL_FORMAT_MONO1_MSB,
                                                   job==Quick?SEEED_EPAPER_REFRESH_PARTIAL:SEEED_EPAPER_REFRESH_FULL);
        if (err!=ESP_OK) Serial.printf("e-paper: %s\n",esp_err_to_name(err));
        pace.done(job==Quick?ink::Pace::Quick:ink::Pace::Clean,err==ESP_OK);
        failed=err!=ESP_OK;
        if (job==Grey) pace.mustClean=true;      // the quick waveform cannot start from grey
        seeed_epaper_panel_model_t model{};
        seeed_epaper_panel_get_model(paper,&model);
        greyThenIdle=job==Grey && model==SEEED_EPAPER_PANEL_SSD1677;
        rested=false; printedAt=millis(); busy=false;
    }
}
// Whoever sets `busy` owns the buffers and the panel until it is cleared.
inline void own() { while (busy.exchange(true)) delay(10); }
inline void send(Job job) { xTaskNotify(printer,job,eSetValueWithOverwrite); }
inline void touchedBlocks(uint16_t*,size_t) { stale=true; }
inline void printGrey() {
    ink::gray(fb,panel.mask(),next,night);
    ink::turnGray(next,turned);
    memset(shown,0,ink::FrameBytes);
    send(Grey);
}
inline void present() {
    panel.flush(fb,touchedBlocks);
    if (panel.newPage) { panel.newPage=false; turnPage=true; }
    if (busy) return;
    if (failed && millis()-printedAt>5000) stale=urgent=true;     // try the same picture again
    // A quick refresh leaves the ink a little grey and a trace of the page before.
    // Once a page has been left alone for a moment, print it again in full black.
    const bool settle=unsettled && millis()-touchedAt>=1500 && millis()-printedAt>=1200;
    if (!stale && !settle && frame==framed) return;
    if (greyNext) { own(); greyNext=stale=turnPage=false; printGrey(); return; }
    if (!settle && !turnPage && frame==framed && !ink::Pace::due(millis(),printedAt,touchedAt,gap,urgent)) return;
    if (busy.exchange(true)) return;
    stale=urgent=failed=false; framed=frame;
    ink::mono(fb,panel.mask(),next,night);
    if (frame.w) ink::ring(next,frame.x,frame.y,frame.w,frame.h,night);
    auto mode=settle?ink::Pace::Clean:pace.choose(turnPage);
    unsettled=mode==ink::Pace::Quick && (turnPage || unsettled);
    turnPage=false;
    if (!settle && !pace.mustClean && !memcmp(next,shown,ink::FrameBytes)) { busy=false; return; }
    memcpy(shown,next,ink::FrameBytes);
    ink::turnMono(next,turned);
    send(mode==ink::Pace::Quick?Quick:Clean);
}
inline bool openPaper() {
    output(PaperOn,1);
    delay(100);
    spi_bus_config_t bus{};
    bus.mosi_io_num=MOSI; bus.miso_io_num=MISO; bus.sclk_io_num=SCK;
    // Zero would claim GPIO0, which is the clock line of the sensors.
    bus.quadwp_io_num=bus.quadhd_io_num=bus.data4_io_num=bus.data5_io_num=bus.data6_io_num=bus.data7_io_num=-1;
    bus.max_transfer_sz=ink::FrameBytes;
    if (spi_bus_initialize(SPI2_HOST,&bus,SPI_DMA_CH_AUTO)!=ESP_OK) return false;
    spi_device_interface_config_t link{};
    link.clock_speed_hz=10000000; link.spics_io_num=PaperCS; link.queue_size=4;
    link.flags=SPI_DEVICE_HALFDUPLEX|SPI_DEVICE_3WIRE;
    spi_device_handle_t device;
    if (spi_bus_add_device(SPI2_HOST,&link,&device)!=ESP_OK) return false;
    seeed_epaper_panel_config_t cfg{};
    cfg.spi_handle=device; cfg.pin_cs=PaperCS; cfg.pin_dc=PaperDC; cfg.pin_rst=PaperReset; cfg.pin_busy=PaperBusy;
    cfg.pin_enable=GPIO_NUM_NC;
    cfg.busy_timeout_ms=30000; cfg.reset_low_ms=20; cfg.reset_high_ms=10;
    cfg.busy_level=0; cfg.busy_level_valid=true; cfg.enable_level=1; cfg.enable_level_valid=true;
    cfg.manual_cs=false; cfg.mirror_x=true;
    // The driver finds out itself whether the panel has an SSD1677 or SSD2677.
    if (seeed_epaper_new_panel(SEEED_EPAPER_PANEL_SSD1677,&cfg,&paper)!=ESP_OK) return false;
    seeed_epaper_panel_model_t model{};
    seeed_epaper_panel_get_model(paper,&model);
    Serial.printf("E-paper controller: %s\n",model==SEEED_EPAPER_PANEL_SSD2677?"SSD2677":"SSD1677");
    return xTaskCreatePinnedToCore(work,"paper",6144,nullptr,2,&printer,0)==pdPASS;
}

// ---- microSD, through the same SPI driver as the display ----
class CardFS : public fs::FS {
    sdmmc_card_t *card=nullptr;
    static constexpr const char *Root="/sdcard";
public:
    CardFS() : fs::FS(fs::FSImplPtr(new VFSImpl())) {}
    bool begin() {
        if (card) return true;
        if (gpio_get_level(CardMissing)) return false;
        if (!gpio_get_level(CardOn)) { gpio_set_level(CardOn,1); delay(100); }
        sdmmc_host_t host=SDSPI_HOST_DEFAULT();
        host.slot=SPI2_HOST; host.max_freq_khz=10000;
        sdspi_device_config_t slot=SDSPI_DEVICE_CONFIG_DEFAULT();
        slot.gpio_cs=CardSelect; slot.host_id=SPI2_HOST;
        esp_vfs_fat_sdmmc_mount_config_t mount{};
        mount.max_files=4;
        esp_err_t err=esp_vfs_fat_sdspi_mount(Root,&host,&slot,&mount,&card);
        if (err!=ESP_OK) { card=nullptr; output(CardSelect,1); Serial.printf("microSD: %s\n",esp_err_to_name(err)); return false; }
        _impl->mountpoint(Root);
        return true;
    }
    void end() {
        if (!card) return;
        _impl->mountpoint(nullptr);
        esp_vfs_fat_sdcard_unmount(Root,card);
        card=nullptr;
        output(CardSelect,1);
    }
};
inline CardFS card;

// ---- buzzer ----
inline void beep(unsigned hz,unsigned ms) { if (sound) tone(Buzzer,hz,ms); }
// Shows the reason at once instead of at the next regular refresh.
inline void alarm() { urgent=true; beep(2400,90); beep(3000,90); beep(2400,160); }

// ---- touch ----
inline uint8_t touchAddr=0;
inline unsigned touchMaxX=480, touchMaxY=800;
inline s3::Touch tapState;
inline bool readReg(uint16_t reg,uint8_t *dst,size_t len) {
    Wire.beginTransmission(touchAddr);
    Wire.write(uint8_t(reg>>8)); Wire.write(uint8_t(reg));
    if (Wire.endTransmission(false)!=0 || Wire.requestFrom(touchAddr,len)!=len) return false;
    return Wire.readBytes(dst,len)==len;
}

// ---- power ----
// True after the given time without touch or buttons, on battery only.
inline bool idle(uint32_t ms) { return millis()-touchedAt>ms && !powered(); }
// Leaves the picture on the paper. Only the clock and the OK button stay awake.
[[noreturn]] inline void sleep() {
    panel.flush(fb,touchedBlocks);
    own();
    printGrey();
    own();
    seeed_epaper_panel_sleep(paper);
    card.end();
    noTone(Buzzer);
    for (int up=0;up<4;) { up=gpio_get_level(Ok)?up+1:0; delay(20); }
    // Seeed's rules: keep the power latch and the paper supply, drop the rest.
    for (auto pin:held) {
        gpio_hold_dis(pin);
        output(pin,pin==Hold || pin==Lock || pin==PaperOn);
        gpio_hold_en(pin);
    }
    gpio_hold_dis(Ok);
    gpio_set_direction(Ok,GPIO_MODE_INPUT); gpio_pullup_en(Ok); gpio_pulldown_dis(Ok);
    gpio_hold_en(Ok);
    esp_sleep_enable_ext1_wakeup_io(1ULL<<Ok,ESP_EXT1_WAKEUP_ANY_LOW);
    gpio_deep_sleep_hold_en();
    Serial.flush();
    esp_deep_sleep_start();
}
}
#define HEXDECK_CARD sticky::card
inline void present() { sticky::present(); }
inline void chirp() { sticky::beep(2400,60); }

inline bool beginPanel() {
    using namespace sticky;
    // The power latch comes first. After sleep the pins are still held.
    output(Hold,1); output(Lock,1);
    gpio_deep_sleep_hold_dis();
    for (auto pin:held) gpio_hold_dis(pin);
    gpio_hold_dis(Ok); rtc_gpio_deinit(Ok);
    output(CardSelect,1); output(CardOn,1); output(MicOn,0); output(ChargeOff,0);
    pinMode(CardMissing,INPUT_PULLUP); pinMode(External,INPUT);
    for (auto pin:{Ok,Up,Down}) pinMode(pin,INPUT_PULLUP);
    Serial.begin(115200);
    delay(100);
    if (Wire1.begin(1,0,100000)) { Wire1.setTimeOut(40); measure(); }
    auto *canvas=static_cast<uint16_t*>(ps_malloc(W*H*2));
    auto *mask=static_cast<uint8_t*>(ps_malloc(ink::FrameBytes));
    fb=static_cast<uint16_t*>(ps_calloc(ink::nativeW*ink::nativeH,2));
    next=static_cast<uint8_t*>(ps_malloc(ink::GrayBytes));
    shown=static_cast<uint8_t*>(ps_calloc(ink::FrameBytes,1));
    turned=static_cast<uint8_t*>(ps_malloc(ink::GrayBytes));
    if (!canvas || !mask || !fb || !next || !shown || !turned || !openPaper()) {
        Serial.println("HEXDECK could not start the e-paper panel. Check PSRAM (OPI) and board selection.");
        return false;
    }
    panel.begin(canvas,mask);
    return true;
}
inline bool beginTouch() {
    using namespace sticky;
    output(TouchOn,1);
    delay(250);
    if (!Wire.begin(3,2,400000)) return false;
    Wire.setTimeOut(40);
    // INT low while reset rises selects address 0x5D.
    output(TouchReset,0); output(TouchInt,0);
    delay(12);
    gpio_set_level(TouchReset,1);
    delay(60);
    pinMode(TouchInt,INPUT);
    for (uint8_t address:{0x5d,0x14}) {
        touchAddr=address;
        uint8_t id[4]{}, size[4];
        if (!readReg(0x8140,id,4) || id[0]!='9') continue;
        if (readReg(0x8048,size,4)) {
            unsigned x=size[0]|size[1]<<8, y=size[2]|size[3]<<8;
            if (x>=100 && y>x && y<=4096) { touchMaxX=x; touchMaxY=y; }
        }
        Serial.printf("GT911 ready at 0x%02x, %u x %u\n",touchAddr,touchMaxX,touchMaxY);
        return true;
    }
    Serial.println("GT911 missing");
    touchAddr=0;
    return false;
}
inline bool readTouch(int &x,int &y) {
    using namespace sticky;
    uint8_t data[9];
    if (!readReg(0x814e,data,sizeof(data))) return false;
    if (data[0]&0x80) {
        Wire.beginTransmission(touchAddr);
        Wire.write(0x81); Wire.write(0x4e); Wire.write(0);
        Wire.endTransmission();
    }
    ink::turnPoint(data+1,touchMaxX,touchMaxY);
    if (!tapState.parse(data[0],data+1,800,480,x,y)) return false;
    touchedAt=millis();
    return true;
}
// 'U', 'D' or 'O' when a button is let go, 'H' once OK has been held for two seconds.
inline char readKey() {
    using namespace sticky;
    static char down=0; static uint32_t since=0; static bool used=true;   // a press from before the start does not count
    char now=!digitalRead(Ok)?'O':!digitalRead(Up)?'U':!digitalRead(Down)?'D':0;
    uint32_t t=millis();
    if (now==down) {
        if (down=='O' && !used && t-since>2000) { used=true; touchedAt=t; return 'H'; }
        if (!down) used=false;
        return 0;
    }
    char was=down; bool counts=was && !used && t-since>=30;
    if (t-since<30 && was) return 0;
    down=now; since=t;
    if (now) { return 0; }
    if (!counts) return 0;
    touchedAt=t;
    return was;
}
