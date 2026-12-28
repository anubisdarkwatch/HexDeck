#pragma once
#include "Arduino.h"
struct FakeWire {
    int who=0,reg=0; uint8_t reply[16];
    void begin(int,int,int) {}
    void setTimeOut(int) {}
    void beginTransmission(int a) { who=a; reg=-1; }
    void write(int v) { if (reg<0) reg=v; }
    int endTransmission() { return who==0x63 || who==0x6A?0:2; }
    size_t requestFrom(uint8_t,size_t n) {
        memset(reply,0,sizeof(reply));
        if (who==0x6A && reg==0x0F) reply[0]=0x6A;
        if (who==0x6A && reg==0x28) memcpy(reply,fake::tilt,6);
        if (who==0x63) { reply[1]=fake::finger; reply[2]=fake::fx>>8; reply[3]=fake::fx; reply[4]=fake::fy>>8; reply[5]=fake::fy; }
        return n;
    }
    size_t readBytes(uint8_t *to,size_t n) { memcpy(to,reply,n); return n; }
};
inline FakeWire Wire;
