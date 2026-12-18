#pragma once
#include "DarkwatchAssets.h"
#include "ToolIcons.h"

namespace darkwatch {
using assets::Mask;
using assets::Face;
constexpr uint16_t black=0x0000, gold=0xFE68, light=0xFF54, red=0xF904;
constexpr uint16_t panelBlack=0x1082, wine=0x4001, ruby=0xB062, sand=0xD590;
constexpr uint16_t outline=0x7264, bronze=0xAB85, brass=0xE528, darkGold=0x51A2;

// All compositing is done one scanline at a time. The panel takes RGB565.
inline uint16_t blend(uint16_t base,uint16_t color,unsigned amount) {
    if (amount==0) return base;
    if (amount>=15) return color;
    unsigned inv=15-amount;
    unsigned r=((base>>11)*inv+(color>>11)*amount+7)/15;
    unsigned g=(((base>>5)&63)*inv+((color>>5)&63)*amount+7)/15;
    unsigned b=((base&31)*inv+(color&31)*amount+7)/15;
    return (r<<11)|(g<<5)|b;
}
inline unsigned alpha(const uint8_t *bits,int index) {
    return (index&1) ? bits[index/2]&15 : bits[index/2]>>4;
}
inline uint16_t row[W];
template<class Pixel>
void paint(int left,int top,int width,int height,Pixel pixel) {
    for (int y=0;y<height;++y) {
        for (int x=0;x<width;++x) row[x]=pixel(x,y);
        panel.pushImage(left,top+y,width,1,row);
    }
}
inline int glyph(char c) { return c>=32 && c<=126 ? c-32 : '?'-32; }
inline int measure(const Face &face,const char *s,int spacing=0) {
    int width=0;
    for (;*s;++s) width+=face.advance[glyph(*s)]+spacing;
    return std::max(0,width-spacing);
}
inline void text(int left,int top,const char *s,const Face &face,uint16_t ink,
                 uint16_t bg=black,int spacing=0) {
    int width=std::min(W-left,measure(face,s,spacing));
    if (width<=0 || left<0 || top<0) return;
    for (int y=0;y<face.height && y+top<H;++y) {
        std::fill_n(row,width,bg);
        int x=0;
        for (auto p=s;*p && x<width;++p) {
            int ch=glyph(*p);
            int begin=(ch*face.height+y)*face.width;
            for (int i=0;i<face.width && i+x<width;++i) {
                unsigned a=alpha(face.bits,begin+i);
                if (a) row[x+i]=blend(bg,ink,a);
            }
            x+=face.advance[ch]+spacing;
        }
        panel.pushImage(left,top+y,width,1,row);
    }
}
inline void center(int left,int top,int w,int h,const char *s,const Face &face,
                   uint16_t ink,uint16_t bg=black,int spacing=0) {
    text(left+(w-measure(face,s,spacing))/2,top+(h-face.height)/2,s,face,ink,bg,spacing);
}
inline void mark(int left,int top,const Mask &logo,uint16_t ink,uint16_t bg=black) {
    paint(left,top,logo.w,logo.h,[&](int x,int y) {
        return blend(bg,ink,alpha(logo.bits,y*logo.w+x));
    });
}
inline void signature(int left,int top,uint16_t markColor) {
    mark(left,top,assets::jackal,markColor);
    text(left+78,top+13,"ANUBIS",assets::brand,red,black,3);
    text(left+78,top+47,"DARKWATCH",assets::brand,gold,black,2);
}
inline uint16_t splashPixel(int x,int y) {
    // Reserve the lower corner for the original jackal and wordmark.
    if ((x>897 && x<1002 && y>574) || (x>=1002 && y>610)) return black;
    unsigned a=alpha(assets::splash.bits,y*W+x);
    if (!a) return black;
    bool bottomWave=y>=504 && y<676 &&
                    ((x<98 && y<619) || (x>=225+(y-576)/8 && (y<644 || x>315)));
    bool radioArc=x>=555 && x<620 && 2*y>481-(x-555) && 2*y<606+(x-555) && y<325;
    bool hexLetters=x>=638 && x<894 && y>=223 && y<325;
    bool accent=bottomWave || radioArc || hexLetters;
    return blend(black,accent?red:gold,a);
}
#include "GlyphRain.h"
inline void splash() {
    paint(0,0,W,H,splashPixel);
    center(385,385,860,60,"COMMAND THE SPECTRUM.",assets::brand,gold,black,6);
    signature(962,604,gold);
    rain::begin(millis(),true);
}
// Symmetric Egyptian wing motif, drawn with metallic steps and a ruby sun.
inline void wing(int cx,int cy,int span) {
    for (int side:{-1,1}) {
        for (int tier=0;tier<3;++tier) {
            int width=span-tier*span/5;
            int x=side==1?cx+12:cx-12-width;
            panel.fillRect(x,cy-5+5*tier,width,2,tier==0?gold:tier==1?brass:bronze);
        }
    }
    for (int dy=-9;dy<=9;++dy) {
        int r=9-abs(dy);
        panel.fillRect(cx-r,cy+dy,2*r+1,1,gold);
        if (r>2) panel.fillRect(cx-r+3,cy+dy,2*r-5,1,red);
    }
}
inline void masthead(bool touchReady) {
    const auto &logo=assets::wordmark;
    paint(26,22,logo.w,logo.h,[&](int x,int y) {
        return blend(black,(x>=81 && x<176)?red:gold,alpha(logo.bits,y*logo.w+x));
    });
    signature(974,10,red);
    center(366,0,548,94,touchReady?"ESP32-S3 4.3\"  /  2.4 GHz + BLE":"TOUCH OFFLINE",
           assets::small,touchReady?sand:red,black,1);
    panel.fillRect(24,106,1232,1,bronze);
    panel.fillRect(24,105,286,3,red);
    panel.fillRect(973,105,283,3,red);
    panel.fillRect(507,98,267,18,black);
    wing(640,106,112);
}
inline uint16_t framePixel(int x,int y,int w,int h) {
    // Paired gold rails with red corners, cut on four diagonals.
    int dx=std::min(x,w-1-x),dy=std::min(y,h-1-y);
    int bevel=dx+dy-18;
    if (bevel<0) return black;
    if (bevel<3) return red;
    if (dx==0 || dy==0) return dx+dy<62?gold:bronze;
    if (dx<3 && dy<46) return brass;
    if (dy<3 && dx<55) return brass;
    if (dx<5 || dy<5) return black;
    if (dx==5 || dy==5 || bevel==8) return darkGold;
    return black;
}
// Repeat the launcher artwork in the space next to tool instructions.
inline void toolMark(int index,int top=218) {
    constexpr int left=997, box=244;
    paint(left,top,box,box,[&](int x,int y)->uint16_t {
        int u=x-(box-assets::iconSize)/2;
        int v=y-(box-assets::iconSize)/2;
        if (u>=0 && v>=0 && u<assets::iconSize && v<assets::iconSize)
            return assets::icons[index][v*assets::iconSize+u];
        return framePixel(x,y,box,box);
    });
}
inline void tile(int index,int left,int top,const char *title) {
    constexpr int w=398,h=262;
    paint(left,top,w,h,[&](int x,int y)->uint16_t {
        if (x<16 || x>=w-16 || y<9 || y>=h-16) return framePixel(x,y,w,h);
        int u=x-(w-assets::iconSize)/2,v=y-6;
        if (u>=0 && v>=0 && u<assets::iconSize && v<assets::iconSize)
            return assets::icons[index][v*assets::iconSize+u];
        return black;
    });
    // Small inlaid ruby at either side of the caption divider.
    panel.fillRect(left+33,top+201,332,1,darkGold);
    for (int cx:{left+31,left+366}) {
        for (int i=-4;i<=4;++i)
            panel.fillRect(cx-4+abs(i),top+201+i,9-2*abs(i),1,red);
    }
    center(left+9,top+202,w-18,52,title,assets::title,light,black,1);
}
inline void menu(bool touchReady) {
    panel.fillScreen(black);
    masthead(touchReady);
    constexpr const char *titles[]={"WI-FI SURVEY","BLE EXPLORER","NETWORK TOOLS",
                                    "WATCH MODE","FIELD LOGGER","SETTINGS"};
    for (int i=0;i<6;++i) tile(i,24+(i%3)*417,133+(i/3)*284,titles[i]);
    rain::begin(millis(),false);
}
// Panel with cut corners: a bright corner edge, a fine rail and a flat
// interior, so text drawn on the fill colour blends cleanly.
inline void bevel(int left,int top,int w,int h,uint16_t fill,uint16_t corner,uint16_t rail,int cut=12) {
    paint(left,top,w,h,[&](int u,int v)->uint16_t {
        int dx=std::min(u,w-1-u),dy=std::min(v,h-1-v);
        int edge=dx+dy-cut;
        if (edge<0) return black;
        if (edge<2 || (dy<2 && dx<40)) return corner;
        if (dx==0 || dy==0) return rail;
        // A soft inner shadow lifts the panel off the black background.
        if (dx==1 || dy==1) return blend(fill,black,6);
        return fill;
    });
}
inline void control(int x,int w,const char *name,bool selected) {
    uint16_t bg=selected?wine:panelBlack;
    bevel(x+5,634,w-10,80,bg,selected?gold:red,selected?red:bronze);
    center(x,634,w,80,name,assets::nav,selected?light:gold,bg,1);
}
// Signal strength as ten rising bars, red when weak and warming to gold.
inline void signalBars(int left,int base,int dbm,uint16_t bg) {
    int bars=std::clamp((dbm+100)/6,0,10);
    for (int k=0;k<10;++k) {
        int h=8+3*k;
        uint16_t color=k<bars?blend(red,gold,std::min(15,k*2)):blend(bg,outline,5);
        panel.fillRect(left+k*12,base-h,8,h,color);
        if (k<bars) panel.fillRect(left+k*12,base-h,8,2,blend(color,light,6));
    }
}
// Vertical bar for channel charts: ruby at the base rising to red, gold cap.
inline void bar(int left,int base,int w,int h,bool focus) {
    if (h<=0) return;
    paint(left,base-h,w,h,[&](int u,int v)->uint16_t {
        if (v<3) return focus?light:gold;
        if (focus) return blend(gold,brass,v*15/h);
        uint16_t c=blend(red,ruby,v*12/h);
        return (u==0 || u==w-1)?blend(c,black,5):c;
    });
}
inline void heading(const char *title,bool watchAction) {
    panel.fillScreen(black);
    panel.fillRect(24,82,1232,1,bronze);
    panel.fillRect(24,81,204,3,red);
    panel.fillRect(1052,81,204,3,red);
    wing(640,82,46);
    mark(26,10,assets::stamp,gold);
    text(90,20,"HEXDECK",assets::title,red,black,1);
    panel.fillRect(278,25,2,31,outline);
    text(302,20,title,assets::title,gold);
    if (watchAction) {
        bevel(966,8,290,66,ruby,gold,red,10);
        center(966,8,290,66,"WATCH",assets::nav,light,ruby,2);
    } else {
        text(962,25,"ANUBIS DARKWATCH",assets::brand,sand,black,1);
    }
}
}
