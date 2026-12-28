#pragma once
#include "Arduino.h"
#define MSBFIRST 1
#define SPI_MODE0 0
struct SPISettings { SPISettings(int,int,int) {} };
// Keeps what the display would show, in its own 240 x 320 way of counting.
struct FakeSPI {
    std::vector<uint16_t> glass=std::vector<uint16_t>(320*172);
    size_t at=0,last=0; int command=0; std::vector<uint8_t> args; bool wrong=false;
    void begin(int,int,int,int) {}
    void beginTransaction(SPISettings) {}
    void endTransaction() {}
    void write(uint8_t v) {
        // PocketBoard.h sends the arguments after each command.
        if (command==0x2B && args.size()<4) { args.push_back(v); if (args.size()==4) { at=((args[0]<<8|args[1])-34)*320; last=((args[2]<<8|args[3])-34+1)*320; command=0; } return; }
        if (command==0x2A && args.size()<4) { args.push_back(v); if (args.size()==4) command=0; return; }
        if (command==0x36 || command==0x3A) { command=0; return; }
        command=v; args.clear();
    }
    void writePixels(const void *p,size_t n) { n/=2; if (at+n>last || last>glass.size()) { wrong=true; return; } memcpy(&glass[at],p,n*2); at+=n; }
};
inline FakeSPI SPI;
