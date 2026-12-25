#pragma once
// Just enough of the Arduino core to run main.cpp on a computer.
#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#define IRAM_ATTR
#define DRAM_ATTR
#define OUTPUT 1
#define SERIAL_8N1 0
extern uint32_t clockMs;
inline uint32_t millis() { return clockMs; }
inline void delay(int ms) { clockMs+=ms; }
inline void pinMode(int,int) {}
inline void digitalWrite(int,int) {}
struct Print {
    std::string out;
    void print(const char *s) { out+=s; }
    void printf(const char *f,...) { char b[160]; va_list a; va_start(a,f); vsnprintf(b,sizeof(b),f,a); va_end(a); out+=b; }
};
struct Stream : Print {
    std::string in;
    int available() { return in.size(); }
    int read() { int c=uint8_t(in[0]); in.erase(0,1); return c; }
    void begin(int,int=0,int=0,int=0) {}
    void setTxTimeoutMs(int) {}
};
extern Stream Serial, Serial0;
