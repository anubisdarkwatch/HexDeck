#pragma once
// Replaces the firmware's S3Board.h: the panel is a canvas in the browser, at the
// full 1280 x 720 the artwork is drawn in.
#include "Arduino.h"
#include "Version.h"
constexpr int W=1280, H=720;
constexpr char BoardName[]="Portable C5", Bands[]="2.4 + 5 GHz";
constexpr char TouchName[]="Browser  /  touch or mouse";
#define HEXDECK_TAG "PORTABLE C5  /  2.4 + 5 GHz + BLE"
#define HEXDECK_LABEL "HEXDECK " HEXDECK_VERSION "  /  Portable C5  /  Anubis Darkwatch"
#define HEXDECK_LINK_AIR
#define HEXDECK_PORTABLE
#define HEXDECK_GPS_HINT "A GPS can be wired to a XIAO or DevKit C5 scanner that is paired in Settings, C5 Link. Then take it where it can see the sky."
struct Canvas {
    static constexpr int Step=16;
    uint16_t pixels[W*H]{};
    bool dirty[H/Step]{};
    void mark(int y,int b) { for (int k=y/Step;k<=(b-1)/Step;++k) dirty[k]=true; }
    void fillRect(int x,int y,int w,int h,uint16_t c) {
        const int r=std::min(W,x+w), b=std::min(H,y+h);
        x=std::max(0,x); y=std::max(0,y);
        if (x>=r || y>=b) return;
        mark(y,b);
        for (int j=y;j<b;++j) std::fill(pixels+j*W+x,pixels+j*W+r,c);
    }
    void pushImage(int x,int y,int w,int h,const uint16_t *src) {
        if (x<0 || y<0 || w<=0 || h<=0 || x+w>W || y+h>H) return;
        mark(y,y+h);
        for (int j=0;j<h;++j) memcpy(pixels+(y+j)*W+x,src+j*w,w*2);
    }
    void fillScreen(uint16_t c) { fillRect(0,0,W,H,c); }
    void drawFastHLine(int x,int y,int n,uint16_t c) { fillRect(x,y,n,1,c); }
    void drawFastVLine(int x,int y,int n,uint16_t c) { fillRect(x,y,1,n,c); }
    void drawRect(int x,int y,int w,int h,uint16_t c) { drawFastHLine(x,y,w,c); drawFastHLine(x,y+h-1,w,c); drawFastVLine(x,y,h,c); drawFastVLine(x+w-1,y,h,c); }
    void drawCircle(int x,int y,int r,uint16_t c) {
        int i=r,j=0,e=1-r;
        while (i>=j) {
            for (int a:{-1,1}) for (int b:{-1,1}) { fillRect(x+a*i,y+b*j,1,1,c); fillRect(x+a*j,y+b*i,1,1,c); }
            j++; if (e<0) e+=2*j+1; else { --i; e+=2*(j-i)+1; }
        }
    }
    void flush() {
        for (int k=0;k<H/Step;) {
            if (!dirty[k]) { ++k; continue; }
            int end=k;
            while (end<H/Step && dirty[end]) dirty[end++]=false;
            port::draw(pixels+k*Step*W,k*Step,(end-k)*Step);
            k=end;
        }
    }
};
inline Canvas panel;
namespace s3 { inline void clock(char *to,size_t n) { port::clock(to,n); } }
inline void present() { panel.flush(); }
inline bool beginPanel() { return true; }
inline bool beginTouch() { return true; }
inline int touched[4][2], touches=0;
inline void touch(int x,int y) { if (touches<4) { touched[touches][0]=std::clamp(x,0,W-1); touched[touches++][1]=std::clamp(y,0,H-1); } }
inline bool readTouch(int &x,int &y) {
    if (!touches) return false;
    x=touched[0][0]; y=touched[0][1]; --touches;
    memmove(touched[0],touched[1],sizeof(touched[0])*3);
    return true;
}
