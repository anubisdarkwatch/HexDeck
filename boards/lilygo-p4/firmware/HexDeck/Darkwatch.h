#pragma once
#include "DarkwatchAssets.h"
#include "ToolIcons.h"
#include "Pages.h"
#include <cmath>

namespace darkwatch {
using assets::Mask;
using assets::Face;
constexpr uint16_t black=0x0000, gold=0xE589, light=0xFF54, red=0xF904;
constexpr uint16_t panelBlack=0x1082, wine=0x4001, ruby=0xB062, sand=0xD590;
constexpr uint16_t outline=0x7264, bronze=0xAB85, brass=0xC4A6, darkGold=0x51A2;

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
// Panels driven by LovyanGFX or M5GFX hand over a group of rows at once, which
// is much quicker than closing the transfer after every row.
template<class P> auto batch(P &p,bool on,int)->decltype(p.startWrite()) { return on?p.startWrite():p.endWrite(); }
template<class P> void batch(P &,bool,long) {}
// The e-paper board prints selected panels in reverse; other panels ignore this.
template<class P> auto reverse(P &p,int x,int y,int w,int h,int cut,bool on,int)->decltype(p.solid(x,y,w,h,cut,on)) { return p.solid(x,y,w,h,cut,on); }
template<class P> void reverse(P &,int,int,int,int,int,bool,long) {}
struct Batch { Batch() { batch(panel,true,0); } ~Batch() { batch(panel,false,0); } };
#ifdef HEXDECK_INK
constexpr int hair=2;          // a single canvas pixel is too faint to print
#else
constexpr int hair=1;
#endif
inline uint16_t row[W];
template<class Pixel>
void paint(int left,int top,int width,int height,Pixel pixel) {
    Batch rows;
    for (int y=0;y<height;++y) {
        for (int x=0;x<width;++x) row[x]=pixel(x,y);
        panel.pushImage(left,top+y,width,1,row);
    }
}
inline bool demo=false;       // made-up data is showing: the home pages say so
constexpr int iconEdge=assets::iconSize;
inline uint16_t iconPixel(int index,int i) { return assets::iconPalette[index][assets::icons[index][i]]; }
inline int glyph(char c) { return c>=32 && c<=126 ? c-32 : '?'-32; }
inline int measure(const Face &face,const char *s,int spacing=0) {
    int width=0;
    for (;*s;++s) width+=face.advance[glyph(*s)]+spacing;
    return std::max(0,width-spacing);
}
inline unsigned glyphAlpha(const Face &face,char c,int x,int y) {
    return x<0 || y<0 || x>=face.width || y>=face.height ? 0 : alpha(face.bits,(glyph(c)*face.height+y)*face.width+x);
}
inline void text(int left,int top,const char *s,const Face &face,uint16_t ink,
                 uint16_t bg=black,int spacing=0) {
    int width=std::min(W-left,measure(face,s,spacing));
    if (width<=0 || left<0 || top<0) return;
    Batch rows;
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
#include "Fx.h"
#include "GlyphRain.h"
inline void splash() {
    paint(0,0,W,H,splashPixel);
    center(385,385,860,60,"COMMAND THE SPECTRUM.",assets::brand,gold,black,6);
    signature(962,604,gold);
}
#ifdef HEXDECK_INK
// Stays on the paper while the board sleeps.
inline void asleep() {
    panel.fillScreen(black);
    splash();
    center(385,452,860,40,"ASLEEP  /  PRESS OK TO WAKE",assets::small,gold,black,2);
}
#endif
#include "Boot.h"
// The finished opening, drawn once into a 1280 x 720 picture.
inline void boot::compose(uint16_t *canvas) {
    const uint8_t *bits=assets::splash.bits;
    for (int y=0;y<720;++y) for (int x=0;x<1280;x+=2)
        if (bits[(y*1280+x)/2]) for (int i=x;i<x+2;++i)
            if (uint16_t c=splashPixel(i,y)) canvas[y*1280+i]=c;
    auto write=[&](int x,int y,const char *s,uint16_t ink,int spacing) {
        const auto &face=assets::brand;
        for (;*s;x+=face.advance[glyph(*s++)]+spacing)
            for (int v=0;v<face.height;++v) for (int u=0;u<face.width;++u)
                if (unsigned a=glyphAlpha(face,*s,u,v)) canvas[(y+v)*1280+x+u]=blend(black,ink,a);
    };
    write(mottoL,mottoT,motto,gold,mottoGap);
    write(1040,617,"ANUBIS",red,3);
    write(1040,651,"DARKWATCH",gold,2);
    const auto &dog=assets::jackal;
    for (int i=0;i<dog.w*dog.h;++i)
        if (unsigned a=alpha(dog.bits,i)) canvas[(604+i/dog.w)*1280+962+i%dog.w]=blend(black,gold,a);
}
// A to Z in red, for the motto's scrambled letters.
inline void boot::composeLetters(uint16_t *canvas) {
    const auto &face=assets::brand;
    int width=measure(face,motto,mottoGap);
    mottoL=385+(860-width)/2; mottoR=mottoL+width;
    mottoT=385+(60-face.height)/2; mottoB=mottoT+face.height;
    for (int i=0;i<26;++i) for (int v=0;v<face.height;++v) for (int u=0;u<face.width;++u)
        if (unsigned a=glyphAlpha(face,char('A'+i),u,v)) canvas[(mottoT+v)*1280+i*letterPitch+u]=blend(black,red,a);
}
// The motto decodes from random letters. Only letters that change are drawn.
inline void boot::words(int from,int to) {
    if (to<MottoAt || from>=MottoAt+MottoFor) return;
    constexpr int count=sizeof(motto)-1;
    // 0 not there yet, 1 settled, 2 just settled, 3 and up scrambled
    auto state=[&](int t,int i) {
        int solved=ramp(t,MottoAt+120,MottoFor-120)*count/256, begun=ramp(t,MottoAt,MottoFor-160)*count/256;
        if (i<solved) return i>=solved-2 && solved<count?2:1;
        return i<begun && motto[i]!=' '?3+int(fx::scramble(i*131+t/60)%26):0;
    };
    Box rows=toPanel(0,mottoT,1280,mottoB);
    for (int i=0,x=mottoL;i<count;++i) {
        int cell=assets::brand.advance[glyph(motto[i])]+mottoGap, now=state(to,i);
        int l=x*OW/1280, r=std::min(mottoR,x+cell)*OW/1280;
        x+=cell;
        if (now==state(from,i)) continue;
        for (int y=rows.t;y<rows.b;++y) {
            const uint16_t *red=letters+(y-rows.t)*OW+(now>=3?(now-3)*letterPitch*OW/1280:0);
            for (int u=0;u<r-l;++u) {
                uint16_t c=now>=3?(u<letterPitch*OW/1280?red[u]:black):now?pic[y*OW+l+u]:black;
                data->line[u]=now==2 && c!=black?heat(c,180):c;
            }
            stage.put(l,y,r-l,data->line);
        }
    }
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
    const char *tag=!touchReady?"TOUCH OFFLINE":demo?fx::brief("DEMO MODE  /  MADE-UP DATA","DEMO MODE"):"T-DISPLAY P4  /  2.4 GHz + BLE";
    center(366,0,548,94,tag,hair>1 && measure(assets::data,tag,1)<=540?assets::data:assets::small,touchReady && !demo?sand:red,black,1);
    panel.fillRect(24,106,1232,hair,bronze);
    panel.fillRect(24,105,286,3,red);
    panel.fillRect(973,105,283,3,red);
    panel.fillRect(507,98,267,18,black);
    wing(640,106,112);
    fx::rule={106,310,506,774,970,6};
}
inline uint16_t framePixel(int x,int y,int w,int h) {
    // Paired gold rails with red corners, cut on four diagonals.
    int dx=std::min(x,w-1-x),dy=std::min(y,h-1-y);
    int bevel=dx+dy-18;
    if (bevel<0) return black;
    if (bevel<3) return red;
    if (dx<hair || dy<hair) return dx+dy<62?gold:bronze;
    if (dx<3 && dy<46) return brass;
    if (dy<3 && dx<55) return brass;
    if (dx<5 || dy<5) return black;
    if (dx==5 || dy==5 || bevel==8) return darkGold;
    return black;
}
// Repeat the launcher artwork in the space next to tool instructions. Its
// rubies keep beating while the screen is open.
inline int markIndex=-1, markTop=0;
inline void toolMark(int index,int top=218,int pulse=0) {
    constexpr int left=997, box=244;
    markIndex=index; markTop=top;
    paint(left,top,box,box,[&](int x,int y)->uint16_t {
        int u=x-(box-assets::iconSize)/2;
        int v=y-(box-assets::iconSize)/2;
        if (u>=0 && v>=0 && u<assets::iconSize && v<assets::iconSize)
            return fx::gem(iconPixel(index,v*assets::iconSize+u),pulse);
        return framePixel(x,y,box,box);
    });
}
inline void icon(int index,int left,int top,int pulse=0) {
    constexpr int n=assets::iconSize;
    paint(left,top,n,n,[&](int x,int y) { return fx::gem(iconPixel(index,y*n+x),pulse); });
}
inline pages::Box tileBox(int group,int i) {
    auto b=pages::box(group,i);
    return {b.x*W/800,b.y*H/480,b.w*W/800,b.h*H/480};
}
inline void tile(int group,int i) {
    auto &e=pages::groups[group].tools[i];
    auto b=tileBox(group,i);
    paint(b.x,b.y,b.w,b.h,[&](int x,int y) { return framePixel(x,y,b.w,b.h); });
    if (!pages::wide(group,i)) {
        icon(int(e.tool),b.x+(b.w-assets::iconSize)/2,b.y+7);
        center(b.x+9,b.y+197,b.w-18,42,e.title,hair>1?assets::nav:assets::title,light);
        // The caption's box covers the lower rails, so draw those again, then
        // the divider with an inlaid ruby at either end.
        paint(b.x,b.y+b.h-6,b.w,6,[&](int x,int y) { return framePixel(x,b.h-6+y,b.w,b.h); });
        panel.fillRect(b.x+33,b.y+199,b.w-66,1,darkGold);
        if (measure(hair>1?assets::nav:assets::title,e.title)<b.w-80) for (int cx:{b.x+31,b.x+b.w-32})
            for (int k=-4;k<=4;++k) panel.fillRect(cx-4+abs(k),b.y+199+k,9-2*abs(k),1,red);
        return;
    }
    icon(int(e.tool),b.x+20,b.y+21);
    panel.fillRect(b.x+226,b.y+34,1,172,darkGold);
    for (int k=-4;k<=4;++k) panel.fillRect(b.x+222+abs(k),b.y+120+k,9-2*abs(k),1,red);
    text(b.x+246,b.y+22,e.title,hair>1?assets::nav:assets::title,light);
#ifndef HEXDECK_INK               // no room at a size that reads well on paper
    text(b.x+247,b.y+74,e.note1,assets::small,sand);
    text(b.x+247,b.y+102,e.note2,assets::small,sand);
#endif
}
inline void control(int x,int w,const char *name,bool selected,bool tab=false);
inline void menu(int group,bool touchReady) {
    panel.fillScreen(black);
    masthead(touchReady);
    markIndex=-1;
    for (int i=0;i<pages::groups[group].count;++i) tile(group,i);
#ifdef HEXDECK_INK
    // Nothing moves here, so the wide tiles show one still of their strip.
    for (int i=pages::firstWide(group);i<pages::groups[group].count;++i) {
        auto t=tileBox(group,i);
        fx::strip(pages::groups[group].tools[i].tool,t.x+248,t.y+88,336,112,2600);
    }
#endif
    for (int i=0;i<=pages::Groups;++i)
        control(i*pages::TabW*W/800,pages::TabW*W/800,i<pages::Groups?pages::groups[i].name:fx::fresh?"UPDATE":"SETTINGS",i==group || (fx::fresh && i==pages::Groups),true);
    rain::begin(millis(),pages::firstWide(group));
}
// Panel with cut corners: a bright corner edge, a fine rail and a flat
// interior, so text drawn on the fill colour blends cleanly.
inline void bevel(int left,int top,int w,int h,uint16_t fill,uint16_t corner,uint16_t rail,int cut=12) {
    reverse(panel,left,top,w,h,cut,fill==wine,0);
#ifdef HEXDECK_INK
    if (corner==darkGold) corner=bronze;       // too faint to print
    if (rail==outline) rail=bronze;
#endif
    paint(left,top,w,h,[&](int u,int v)->uint16_t {
        int dx=std::min(u,w-1-u),dy=std::min(v,h-1-v);
        int edge=dx+dy-cut;
        if (edge<0) return black;
        if (edge<2 || (dy<2 && dx<40)) return corner;
        if (dx<hair || dy<hair) return rail;
        // A soft inner shadow lifts the panel off the black background.
        if (dx==1 || dy==1) return blend(fill,black,6);
        return fill;
    });
}
inline void control(int x,int w,const char *name,bool selected,bool tab) {      // tab: one size for all in the row
    uint16_t bg=selected?wine:panelBlack;
    bevel(x+5,634,w-10,80,bg,selected?gold:red,selected?red:bronze);
    const auto &face=hair>1 && !tab && measure(assets::title,name,1)<=w-34?assets::title:assets::nav;
    center(x,634,w,80,name,face,selected?light:gold,bg,1);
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
    panel.fillRect(24,82,1232,hair,bronze);
    panel.fillRect(24,81,204,3,red);
    panel.fillRect(1052,81,204,3,red);
    wing(640,82,46);
    fx::rule={82,230,580,700,1050,6}; markIndex=-1;
    mark(26,10,assets::stamp,gold);
#ifdef HEXDECK_INK
    text(94,16,title,assets::title,gold);
    if (!watchAction && 94+measure(assets::title,title)>940) return;
#else
    text(90,20,"HEXDECK",assets::title,red,black,1);
    panel.fillRect(278,25,2,31,outline);
    text(302,20,title,assets::title,gold);
#endif
    if (watchAction) {
        const uint16_t fill=hair>1?wine:ruby;
        bevel(966,8,290,66,fill,gold,red,10);
        center(966,8,290,66,"WATCH",assets::nav,light,fill,2);
    } else {
        text(962,25,"ANUBIS DARKWATCH",assets::brand,sand,black,1);
    }
}
// Motion for the home pages and for every tool screen.
inline void homeTick(int group,uint32_t now) {
    if (!rain::enabled) return;
    rain::tick(now);
    if (!fx::due(now)) return;
    fx::ruleTick(now);
    int count=pages::groups[group].count;
    // One icon beats at a time, moving from tile to tile.
    constexpr unsigned beat=1700;
    int turn=(now/beat)%count, pulse=fx::heartbeat(now,beat);
    auto b=tileBox(group,turn);
    bool small=!pages::wide(group,turn);
    icon(int(pages::groups[group].tools[turn].tool),b.x+(small?(b.w-assets::iconSize)/2:20),b.y+(small?7:21),pulse);
    // The wide tiles take turns, so each frame draws half of the strips.
    for (int i=pages::firstWide(group)+(fx::frame&1);i<count;i+=2) {
        auto t=tileBox(group,i);
        fx::strip(pages::groups[group].tools[i].tool,t.x+248,t.y+146,336,60,now);
    }
}
inline void ambient(uint32_t now) {
    if (!rain::enabled || !fx::due(now)) return;
    fx::ruleTick(now);
    if (markIndex>=0 && (fx::frame&1)) toolMark(markIndex,markTop,fx::heartbeat(now,2600));
}
}
