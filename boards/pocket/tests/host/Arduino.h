// A stand-in for the Arduino core, so the pocket firmware's real main.cpp runs
// on a PC with its made-up demo data. Every library header here includes this.
#pragma once
#include <cassert>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <functional>
#include <initializer_list>
#include <map>
#include <string>
#include <vector>
#define ARDUINO_USB_CDC_ON_BOOT 1
namespace fake {
inline uint32_t now=1000;
inline int pins[64];                  // levels read back; the buttons are active low
inline int millivolts=1300;           // battery divider
inline bool finger=false; inline int fx=0,fy=0;       // raw portrait position
inline int16_t tilt[3]={-16000,0,0};
inline std::map<std::string,std::string> kept;
}
inline uint32_t millis() { return fake::now; }
namespace fake { inline std::function<void()> waited; }
inline void delay(uint32_t ms) { fake::now+=ms; if (fake::waited) fake::waited(); }
enum { LOW,HIGH,INPUT,OUTPUT,INPUT_PULLUP };
inline void pinMode(int pin,int mode) { if (mode==INPUT_PULLUP) fake::pins[pin]=1; }
inline void digitalWrite(int,int) {}
inline int digitalRead(int pin) { return fake::pins[pin]; }
inline void analogWrite(int,int) {}
inline int analogReadMilliVolts(int) { return fake::millivolts; }
inline void *ps_calloc(size_t n,size_t size) { return calloc(n,size); }
inline uint32_t esp_random() { return rand(); }
class String {
public:
    std::string s;
    String(const char *t="") : s(t) {}
    String(int n) : s(std::to_string(n)) {}
    const char *c_str() const { return s.c_str(); }
    unsigned length() const { return s.size(); }
    String operator+(const String &o) const { String r; r.s=s+o.s; return r; }
    bool operator==(const String &o) const { return s==o.s; }
    bool operator!=(const String &o) const { return s!=o.s; }
    void toCharArray(char *to,size_t n) const { snprintf(to,n,"%s",s.c_str()); }
};
struct FakeSerial { void begin(int) {} void printf(const char *,...) {} };
enum { SERIAL_8N1 };
struct FakeUart { void begin(int,int,int,int) {} void end() {} void setRxBufferSize(int) {} int available() { return 0; } int read() { return -1; } void print(const char*) {} void write(const char*) {} int availableForWrite() { return 100; } operator bool() { return true; } };
inline FakeUart Serial1;
inline FakeSerial Serial;
struct HWCDC { static bool isPlugged() { return false; } };
struct { void restart() {} } inline ESP;
