#pragma once
// HEXDECK Lite drawing kit: the Darkwatch look redrawn for 320 x 240 panels.
// Same function names as the full-size kit, so main.cpp is shared logic.
#include "LiteAssets.h"

namespace darkwatch {
using assets::Face;
using assets::Image;
constexpr uint16_t black=0x0000, gold=0xFE68, light=0xFF54, red=0xF904;
constexpr uint16_t panelBlack=0x1082, wine=0x4001, ruby=0xB062, sand=0xD590;
constexpr uint16_t outline=0x7264, bronze=0xAB85, brass=0xE528, darkGold=0x51A2;
constexpr int HeaderH=29, NavTop=211;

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
    if (left<0 || top<0 || left+width>W || top+height>H || width<=0) return;
    for (int y=0;y<height;++y) {
        for (int x=0;x<width;++x) row[x]=pixel(x,y);
        panel.pushImage(left,top+y,width,1,row);
    }
}
inline void image(int left,int top,const Image &im) {
    panel.pushImage(left,top,im.w,im.h,im.pixels);
}
inline void icon(int index,int left,int top,bool big) {
    int n=big?assets::bigIcon:assets::smallIcon;
    panel.pushImage(left,top,n,n,(big?assets::icons56:assets::icons22)+index*n*n);
}
inline int glyph(char c) { return c>=32 && c<=126 ? c-32 : '?'-32; }
inline int measure(const Face &face,const char *s,int spacing=0) {
    int width=0;
    for (;*s;++s) width+=face.advance[glyph(*s)]+spacing;
    return std::max(0,width-spacing);
}
// Text is clipped to the panel; a cut-off line ends in the background colour.
inline void text(int left,int top,const char *s,const Face &face,uint16_t ink,
                 uint16_t bg=black,int spacing=0) {
    if (left<0) left=0;
    int width=std::min(W-left,measure(face,s,spacing)+face.cell);
    if (width<=0 || top<0) return;
    for (int y=0;y<face.height && y+top<H;++y) {
        std::fill_n(row,width,bg);
        int x=0;
        for (auto p=s;*p && x<width;++p) {
            int ch=glyph(*p);
            int begin=(ch*face.height+y)*face.cell;
            for (int i=0;i<face.cell && i+x<width;++i) {
                unsigned a=alpha(face.bits,begin+i);
                if (a) row[x+i]=blend(row[x+i],ink,a);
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
// Draw at most maxWidth pixels of text, ending in ".." when it had to be cut.
inline void fitted(int left,int top,const char *s,const Face &face,uint16_t ink,uint16_t bg,int maxWidth) {
    char buf[72];
    snprintf(buf,sizeof(buf),"%s",s);
    if (measure(face,buf)>maxWidth) {
        size_t n=strlen(buf);
        while (n>1 && (buf[n]=0, measure(face,buf)+measure(face,"..")>maxWidth)) --n;
        strcat(buf,"..");
    }
    text(left,top,buf,face,ink,bg);
}
inline uint16_t splashPixel(int x,int y) {
    y-=30;
    return y>=0 && y<assets::splash.h ? assets::splash.pixels[y*assets::splash.w+x] : black;
}
#include "GlyphRain.h"
inline void splash() {
    panel.fillScreen(black);
    image(0,30,assets::splash);
    rain::begin(millis(),true);
}
inline void wing(int cx,int cy,int span) {
    for (int side:{-1,1}) {
        for (int tier=0;tier<3;++tier) {
            int width=span-tier*span/4;
            int x=side==1?cx+5:cx-5-width;
            panel.fillRect(x,cy-2+2*tier,width,1,tier==0?gold:tier==1?brass:bronze);
        }
    }
    for (int dy=-4;dy<=4;++dy) {
        int r=4-abs(dy);
        panel.fillRect(cx-r,cy+dy,2*r+1,1,gold);
        if (r>1) panel.fillRect(cx-r+2,cy+dy,2*r-3,1,red);
    }
}
inline void rule(int y,int span) {
    panel.fillRect(4,y,312,1,bronze);
    panel.fillRect(4,y-1,72,2,red);
    panel.fillRect(244,y-1,72,2,red);
    wing(160,y,span);
}
inline void masthead(bool touchReady) {
    image(6,6,assets::wordmark);
    image(222,4,assets::signature);
    if (!touchReady) text(140,13,"TOUCH OFFLINE",assets::brand,red);
    rule(39,26);
}
// Gold rail frame with red corner cuts, sized for the Lite tiles and panels.
inline uint16_t framePixel(int x,int y,int w,int h) {
    int dx=std::min(x,w-1-x),dy=std::min(y,h-1-y);
    int edge=dx+dy-6;
    if (edge<0) return black;
    if (edge<1) return red;
    if (dx==0 || dy==0) return dx+dy<24?gold:bronze;
    if (dx==2 || dy==2) return darkGold;
    return black;
}
// The full-size screens show the tool artwork beside the text. Here it sits
// in the header's right corner so the text keeps the whole width.
inline bool watchShown=false;
inline void toolMark(int index,int=0) {
    if (watchShown) return;
    icon(index,W-assets::smallIcon-4,3,false);
}
inline void tile(int index,int left,int top,const char *title) {
    constexpr int w=101,h=92;
    paint(left,top,w,h,[](int x,int y){ return framePixel(x,y,w,h); });
    icon(index,left+(w-assets::bigIcon)/2,top+5,true);
    panel.fillRect(left+10,top+66,w-20,1,darkGold);
    for (int cx:{left+9,left+w-10}) {
        for (int i=-2;i<=2;++i) panel.fillRect(cx-2+abs(i),top+66+i,5-2*abs(i),1,red);
    }
    center(left+4,top+68,w-8,20,title,assets::brand,light,black);
}
inline void menu(bool touchReady) {
    panel.fillScreen(black);
    masthead(touchReady);
    constexpr const char *titles[]={"WI-FI SURVEY","BLE EXPLORER","NETWORK",
                                    "WATCH MODE","FIELD LOGGER","SETTINGS"};
    // Tiles match the 800 x 480 hit regions in main.cpp scaled to the panel.
    for (int i=0;i<6;++i) tile(i,5+(i%3)*105,42+(i/3)*94,titles[i]);
    rain::begin(millis(),false);
}
inline void bevel(int left,int top,int w,int h,uint16_t fill,uint16_t corner,uint16_t rail,int cut=4) {
    paint(left,top,w,h,[&](int u,int v)->uint16_t {
        int dx=std::min(u,w-1-u),dy=std::min(v,h-1-v);
        int edge=dx+dy-cut;
        if (edge<0) return black;
        if (edge<1 || (dy<1 && dx<14)) return corner;
        if (dx==0 || dy==0) return rail;
        return fill;
    });
}
inline void control(int x,int w,const char *name,bool selected) {
    uint16_t bg=selected?wine:panelBlack;
    bevel(x+2,NavTop,w-4,28,bg,selected?gold:red,selected?red:bronze);
    const auto &face=measure(assets::nav,name)>w-8?assets::small:assets::nav;
    center(x,NavTop,w,28,name,face,selected?light:gold,bg);
}
inline void signalBars(int left,int base,int dbm,uint16_t bg) {
    int bars=std::clamp((dbm+100)/12,0,5);
    for (int k=0;k<5;++k) {
        int h=3+2*k;
        uint16_t color=k<bars?blend(red,gold,std::min(15,k*4)):blend(bg,outline,5);
        panel.fillRect(left+k*4,base-h,3,h,color);
    }
}
inline void bar(int left,int base,int w,int h,bool focus) {
    if (h<=0) return;
    paint(left,base-h,w,h,[&](int u,int v)->uint16_t {
        if (v<1) return focus?light:gold;
        if (focus) return blend(gold,brass,v*15/h);
        return blend(red,ruby,v*12/h);
    });
}
inline void heading(const char *title,bool watchAction) {
    panel.fillScreen(black);
    rule(HeaderH-1,14);
    image(3,3,assets::stamp);
    text(21,4,"HEXDECK",assets::title,red);
    int left=22+measure(assets::title,"HEXDECK");
    panel.fillRect(left+3,7,1,14,outline);
    text(left+8,4,title,assets::title,gold);
    watchShown=watchAction;
    if (watchAction) {
        bevel(244,2,72,24,ruby,gold,red);
        center(244,2,72,24,"WATCH",assets::nav,light,ruby,1);
    }
}
}
