#pragma once
// Seeed Studio 1.47" Touch Display powered by XIAO ESP32-S3 Plus: ESP32-S3R8
// (16 MB flash, 8 MB octal PSRAM), 172 x 320 JD9853A IPS panel, AXS5106L touch,
// LSM6DS3TR-C motion sensor, microSD on the display's SPI bus, two buttons and a
// lithium cell. Pins are from Seeed's schematic and the Arduino pin map.
#include "PocketCanvas.h"
#include "Version.h"
#include <SPI.h>
#include <Wire.h>
#include <esp_arduino_version.h>
#if ESP_ARDUINO_VERSION < ESP_ARDUINO_VERSION_VAL(3,3,0)
#error Use Arduino-ESP32 3.3 or newer.
#endif
#if !ARDUINO_USB_CDC_ON_BOOT
#error Turn on USB CDC On Boot. The serial port pins select the microSD card and touch here.
#endif

#define HEXDECK_POCKET                 // one thing at a time, in large type
constexpr char BoardName[]="HEXDECK Pocket", Bands[]="2.4 GHz";
constexpr char TouchName[]="AXS5106L touch";
#define HEXDECK_LABEL "HEXDECK Pocket " HEXDECK_VERSION
#define HEXDECK_OTA "pocket"
// C5 scanner, H2 module or GPS: header pins D11 and D12, either way round.
#define HEXDECK_LINK_A 38
#define HEXDECK_LINK_B 39
#define HEXDECK_LINK_AIR               // or a C5 scanner on any USB charger, over Bluetooth
#define HEXDECK_LINK_RING 4096         // bytes to keep for each of the three
// Wi-Fi and Bluetooth share one radio here. Not a multiple of the 100 ms between
// a scanner's adverts, so the looks and the adverts do not keep missing each other.
#define HEXDECK_LOOK_EVERY 112
#define HEXDECK_GPS_HINT "Wire a 3.3 V serial GPS to pins D11 and D12. TX and RX can go either way round. Then take it where it can see the sky."
#define HEXDECK_ALARM() pocket::alarm()

constexpr int CardCS=43,CardSCK=7,CardMISO=8,CardMOSI=9,CardClock=10000000;
inline pocket::Canvas panel;
namespace pocket {
constexpr int LcdCS=3,LcdDC=4,Reset=13,Light=12,Sda=5,Scl=6,Next=11,Ok=42,Cell=10;
constexpr uint8_t TouchAt=0x63;
inline bool turned=false;              // the picture is upside down
inline bool canTurn=false;             // there is a motion sensor
inline uint8_t motionAt=0;
inline int bright=3;                   // 1 to 4
inline bool rests=true;                // the screen dims and goes dark by itself
inline uint32_t usedAt=0;
inline int lit=-1;                     // backlight now
inline int cell=-1;                    // charge in percent, or -1
inline void (*compose)()=nullptr;      // finishes the picture before it is sent

// ---- display ----
inline void command(uint8_t c,std::initializer_list<uint8_t> data={}) {
    digitalWrite(LcdDC,LOW); SPI.write(c); digitalWrite(LcdDC,HIGH);
    for (uint8_t v:data) SPI.write(v);
}
struct Bus {
    Bus() { SPI.beginTransaction(SPISettings(40000000,MSBFIRST,SPI_MODE0)); digitalWrite(LcdCS,LOW); }
    ~Bus() { digitalWrite(LcdCS,HIGH); SPI.endTransaction(); }
};
inline void direct() { command(0x36,{uint8_t(turned?0xE8:0x28)}); }     // landscape, and its reverse
inline void window(int from,int to) {
    constexpr int Side=34;             // the glass sits in the middle of a 240-pixel memory
    auto hi=[](int v) { return uint8_t(v>>8); }; auto lo=[](int v) { return uint8_t(v); };
    command(0x2A,{0,0,hi(W-1),lo(W-1)});
    command(0x2B,{hi(from+Side),lo(from+Side),hi(to-1+Side),lo(to-1+Side)});
    command(0x2C);
}
inline void light(int v) { if (v!=lit) { lit=v; analogWrite(Light,v); } }
inline void send(uint32_t now) {
    static uint16_t rows[8*W];
    int from,to;
    if (!panel.frame(now,from,to)) return;
    Bus bus;
    window(from,to);
    for (int y=from;y<to;) {
        int n=std::min(8,to-y);
        for (int i=0;i<n;++i) panel.row(y+i,rows+i*W);
        SPI.writePixels(rows,n*W*2);
        y+=n;
    }
}
inline void turn(bool over) {
    if (over==turned) return;
    turned=over;
    { Bus bus; direct(); }
    panel.touch(0,H);
}

// ---- battery, motion, buttons ----
inline bool hosted() { return HWCDC::isPlugged(); }       // a computer is on the USB port
inline void measure() {
    int sum=0;
    for (int i=0;i<16;++i) sum+=analogReadMilliVolts(Cell);
    int mv=sum/16*476/160;                                // 316k over 160k
    if (mv<2800) { cell=-1; return; }                     // no cell, or switched off
    static int slow=0;
    slow=slow?(slow*7+mv)/8:mv;
    cell=charge(slow);
}
inline bool peek(uint8_t at,uint8_t reg,uint8_t *to,size_t n) {
    Wire.beginTransmission(at); Wire.write(reg);
    return Wire.endTransmission()==0 && Wire.requestFrom(at,n)==n && Wire.readBytes(to,n)==n;
}
inline void poke(uint8_t at,uint8_t reg,uint8_t v) { Wire.beginTransmission(at); Wire.write(reg); Wire.write(v); Wire.endTransmission(); }
inline void findMotion() {
    for (uint8_t at:{0x6A,0x6B}) {
        uint8_t id=0;
        if (!peek(at,0x0F,&id,1) || (id!=0x6A && id!=0x69 && id!=0x6C)) continue;
        poke(at,0x12,0x44); poke(at,0x10,0x30);           // 52 readings a second, 2 g
        motionAt=at; canTurn=true;
        return;
    }
}
inline void awake() { usedAt=millis(); }
inline void alarm() { panel.alarm(millis()); awake(); }
inline int followTurn=0;               // 0 by itself, 1 one way, 2 the other
// Turns the picture with the board, and lights it when the board is picked up.
inline void feelMotion(uint32_t now) {
    static uint32_t at=0; static float mean[3]{}; static int votes=0;
    if (followTurn) turn(followTurn==2);
    if (!motionAt || now-at<100) return;
    at=now;
    int16_t raw[3];
    if (!peek(motionAt,0x28,reinterpret_cast<uint8_t*>(raw),6)) return;
    float g[3], moved=0;
    for (int i=0;i<3;++i) { g[i]=raw[i]/16384.f; moved+=std::fabs(g[i]-mean[i]); mean[i]+=(g[i]-mean[i])*.2f; }
    if (moved>.45f && now-usedAt>2000 && lit<40) awake();
    // Along the long side of the screen when it lies on its long edge.
    bool wants=mean[0]>0;
    votes=std::fabs(mean[0])>.45f && wants!=turned?votes+1:0;
    if (votes>=5 && !followTurn) { votes=0; turn(wants); }
}
inline Finger finger;
inline Button next, ok;
inline bool dark() { return lit==0; }
// The screen dims after a while and then goes dark. Tools keep running.
inline void shine(uint32_t now) {
    static const int levels[]={40,90,160,255};
    int full=levels[std::clamp(bright,1,4)-1];
    uint32_t idle=now-usedAt;
    if (!rests || hosted() || idle<45000) light(full);
    else light(idle<90000?std::max(12,full/6):0);
}
inline Move gesture() {
    static uint32_t at=0; static bool waking=false;
    uint32_t now=millis();
    if (now-at<10) return Move::None;
    at=now;
    uint8_t d[6]{};
    bool down=peek(TouchAt,1,d,6) && (d[1]&15) && (d[1]&15)<3;
    int nx=(d[2]&15)<<8|d[3], ny=(d[4]&15)<<8|d[5];       // portrait, from the far corner
    if (down && (nx>=H || ny>=W)) return Move::None;
    if (down && !finger.down()) waking=lit<40 && now-usedAt>40000;
    if (down) awake();
    Move m=turned?finger.feed(down,W-1-ny,H-1-nx,now):finger.feed(down,ny,nx,now);
    if (m!=Move::None && waking) return Move::None;       // that touch only woke the screen
    return m;
}
// 1 for a short press and 2 for a long one, or 0.
inline int pressed(Button &b,int pin) {
    const bool down=digitalRead(pin)==LOW, sleepy=lit<40 && millis()-usedAt>40000;
    static bool waking=false;
    if (down) { if (sleepy) waking=true; awake(); }
    int p=int(b.feed(down,millis()));
    if (p && waking) { waking=false; return 0; }
    return p;
}
}
namespace s3 { inline void clock(char *,size_t) {} }   // no clock on this board

inline bool beginPanel() {
    using namespace pocket;
    // The card shares the bus: keep it off until it is used.
    for (int pin:{CardCS,LcdCS,LcdDC,Reset}) { pinMode(pin,OUTPUT); digitalWrite(pin,HIGH); }
    pinMode(Next,INPUT_PULLUP); pinMode(Ok,INPUT_PULLUP);
    pinMode(Light,OUTPUT); light(0);
    Serial.begin(115200);
    if (!panel.begin([](size_t n) { return ps_calloc(1,n); })) return false;
    SPI.begin(CardSCK,CardMISO,CardMOSI,-1);
    // One reset line for the panel and the touch controller.
    delay(10); digitalWrite(Reset,LOW); delay(60); digitalWrite(Reset,HIGH); delay(180);
    { Bus bus; command(0x11); }
    delay(125);
    { Bus bus; command(0x3A,{0x55}); direct(); command(0x20); command(0x13); }
    send(millis());
    { Bus bus; command(0x29); }
    delay(20);
    awake(); measure();
    light(160);
    return true;
}
inline bool beginTouch() {
    Wire.begin(pocket::Sda,pocket::Scl,400000);
    Wire.setTimeOut(20);
    pocket::findMotion();
    uint8_t d[6];
    bool found=false;
    for (int i=0;i<10 && !(found=pocket::peek(pocket::TouchAt,1,d,6));++i) delay(20);
    Serial.printf("HEXDECK Pocket: touch %s, motion %s, cell %d%%\n",found?"found":"missing",pocket::motionAt?"found":"missing",pocket::cell);
    return found;
}
inline bool readTouch(int &x,int &y) {
    if (pocket::gesture()!=pocket::Move::Tap) return false;
    x=pocket::finger.x; y=pocket::finger.y;
    return true;
}
inline void present() {
    if (pocket::compose) pocket::compose();
    uint32_t now=millis();
    pocket::shine(now);
    if (!pocket::dark()) pocket::send(now);
}
