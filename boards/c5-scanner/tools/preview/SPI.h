#pragma once
#include "Arduino.h"
struct SPISettings { SPISettings(int,int,int) {} };
struct SPIClass {
    void begin(int,int,int,int) {}
    void beginTransaction(SPISettings) {}
    uint8_t transfer(uint8_t) { return 0; }
    void writePixels(const void *,uint32_t);
};
inline SPIClass SPI;
