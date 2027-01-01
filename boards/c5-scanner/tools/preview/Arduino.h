// Host stand-ins so Screen.h can be rendered to PNG frames on a PC.
#pragma once
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#define HIGH 1
#define LOW 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define MSBFIRST 1
#define SPI_MODE0 0
inline uint32_t fakeNow=0;
inline uint32_t millis() { return fakeNow; }
inline void delay(int) {}
inline void pinMode(int,int) {}
inline void digitalWrite(int,int) {}
inline void delayMicroseconds(unsigned) {}
inline void ledcAttach(int,int,int) {}
inline int fakeLight=0;
inline void ledcWrite(int,int duty) { fakeLight=duty; }
inline int digitalRead(int) { return HIGH; }
