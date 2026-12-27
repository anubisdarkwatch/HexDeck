#pragma once
// The Darkwatch look for a 320 x 172 screen of an inch and a half. The function
// names are those of the full-size kit, so main.cpp is shared logic. Titles,
// lines and controls are collected in a sheet first; Deck.h then shows them in
// large type, a page at a time.
#include "PocketAssets.h"
#include "Pages.h"
#include <cmath>
#include <string>
#include <vector>

namespace darkwatch {
using assets::Face;
using assets::Image;
constexpr uint16_t black=0x0000, gold=0xE589, light=0xFF54, red=0xF904;
constexpr uint16_t panelBlack=0x1082, wine=0x4001, ruby=0xB062, sand=0xD590;
constexpr uint16_t outline=0x7264, bronze=0xAB85, brass=0xC4A6, darkGold=0x51A2;
constexpr int HeaderH=30;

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
inline void batch(pocket::Canvas &,bool,int) {}
inline uint16_t row[W];
template<class Pixel>
void paint(int left,int top,int width,int height,Pixel pixel) {
    if (panel.veil || left<0 || top<0 || left+width>W || top+height>H || width<=0) return;
    for (int y=0;y<height;++y) {
        for (int x=0;x<width;++x) row[x]=pixel(x,y);
        panel.pushImage(left,top+y,width,1,row);
    }
}
inline void image(int left,int top,const Image &im) { panel.pushImage(left,top,im.w,im.h,im.pixels); }
inline int glyph(char c) { return c>=32 && c<=126 ? c-32 : '?'-32; }
inline int measure(const Face &face,const char *s,int spacing=0) {
    int width=0;
    for (;*s;++s) width+=face.advance[glyph(*s)]+spacing;
    return std::max(0,width-spacing);
}
inline unsigned glyphAlpha(const Face &face,char c,int x,int y) {
    return x<0 || y<0 || x>=face.cell || y>=face.height ? 0 : alpha(face.bits,(glyph(c)*face.height+y)*face.cell+x);
}
// Text over whatever is already there. amount 0-15 fades it.
inline void over(int left,int top,const char *s,const Face &face,uint16_t ink,unsigned amount=15) {
    if (panel.veil || !amount) return;
    for (;*s && left<W;left+=face.advance[glyph(*s++)]) {
        int base=glyph(*s)*face.height*face.cell;
        for (int y=0;y<face.height;++y) {
            if (top+y<0 || top+y>=H) continue;
            uint16_t *to=panel.fb+(top+y)*W+left;
            for (int x=0;x<face.cell;++x) {
                unsigned a=alpha(face.bits,base+y*face.cell+x);
                if (a && left+x>=0 && left+x<W) to[x]=blend(to[x],ink,a*amount/15);
            }
        }
    }
    panel.touch(std::max(0,top),face.height);
}
inline void text(int left,int top,const char *s,const Face &face,uint16_t ink,uint16_t bg=black,int spacing=0) {
    left=std::max(0,left);
    int width=std::min(W-left,measure(face,s,spacing)+1);
    if (width<=0 || top<0) return;
    for (int y=0;y<face.height && y+top<H;++y) {
        std::fill_n(row,width,bg);
        int x=0;
        for (auto p=s;*p && x<width;++p) {
            int ch=glyph(*p), begin=(ch*face.height+y)*face.cell;
            for (int i=0;i<face.cell && i+x<width;++i)
                if (unsigned a=alpha(face.bits,begin+i)) row[x+i]=blend(row[x+i],ink,a);
            x+=face.advance[ch]+spacing;
        }
        panel.pushImage(left,top+y,width,1,row);
    }
}
inline void center(int left,int top,int w,int h,const char *s,const Face &face,uint16_t ink,uint16_t bg=black,int spacing=0) {
    text(left+(w-measure(face,s,spacing))/2,top+(h-face.height)/2,s,face,ink,bg,spacing);
}
// The text, shortened with ".." to fit.
inline std::string cut(const char *s,const Face &face,int most) {
    std::string t=s;
    if (measure(face,s)<=most) return t;
    while (t.size()>1 && measure(face,(t+"..").c_str())>most) t.pop_back();
    while (t.size()>1 && t.back()==' ') t.pop_back();
    return t+"..";
}
inline uint16_t splashPixel(int x,int y) {
    y+=4;                                  // the picture is 180 rows high
    return y>=0 && y<assets::splash.h ? assets::splash.pixels[y*assets::splash.w+x] : black;
}
#include "Fx.h"
inline bool demo=false;
constexpr int iconEdge=56;
inline uint16_t iconPixel(int index,int i) { return assets::icons56[index*iconEdge*iconEdge+i]; }
#include "GlyphRain.h"
inline void splash() { paint(0,0,W,H,splashPixel); }
#include "Boot.h"
inline void boot::words(int from,int to) {
    if (to>=MottoAt && from<MottoAt+MottoFor) show(570,392,1060,440);
}
inline void boot::compose(uint16_t *) {}
inline void boot::composeLetters(uint16_t *) {}
// Gold rail frame with red corner cuts.
inline uint16_t framePixel(int x,int y,int w,int h) {
    int dx=std::min(x,w-1-x),dy=std::min(y,h-1-y), edge=dx+dy-6;
    if (edge<0) return black;
    if (edge<1) return red;
    if (dx==0 || dy==0) return dx+dy<24?gold:bronze;
    if (dx==2 || dy==2) return darkGold;
    return black;
}
inline void bevel(int left,int top,int w,int h,uint16_t fill,uint16_t corner,uint16_t rail,int cut=4) {
    paint(left,top,w,h,[&](int u,int v)->uint16_t {
        int dx=std::min(u,w-1-u),dy=std::min(v,h-1-v), edge=dx+dy-cut;
        if (edge<0) return black;
        if (edge<1 || (dy<1 && dx<14)) return corner;
        return dx==0 || dy==0?rail:fill;
    });
}
inline void signalBars(int left,int base,int dbm,uint16_t bg) {
    int bars=std::clamp((dbm+100)/12,0,5);
    for (int k=0;k<5;++k) {
        int h=5+4*k;
        panel.fillRect(left+k*7,base-h,5,h,k<bars?blend(red,gold,std::min(15,k*4)):blend(bg,outline,5));
    }
}
inline void bar(int left,int base,int w,int h,bool focus) {
    if (h<=0) return;
    paint(left,base-h,w,h,[&](int,int v)->uint16_t {
        if (v<1) return focus?light:gold;
        return focus?blend(gold,brass,v*15/h):blend(red,ruby,v*12/h);
    });
}
// What the open screen wants to show, in main.cpp's 800 x 480 space.
inline int way=1;                      // the next screen comes from the right, or -1: from the left
namespace sheet {
struct Line { int x,y,size; std::string text; };
struct Action { int x; std::string name; bool on; };      // x: where main.cpp expects the tap
inline std::string title;
inline std::vector<Line> lines;
inline std::vector<Action> actions;
inline int mark=-1, scroll=0, crossX=-1, crossY=-1;
inline bool watch=false, stale=true, opened=false;        // opened: not the same screen as before
inline void open(const char *name,bool watchAction) {
    if (title!=name) { panel.veil=false; panel.slide(way,millis()); panel.fillScreen(black); title=name; scroll=0; opened=true; }
    lines.clear(); actions.clear(); mark=crossX=-1; watch=watchAction; stale=true;
}
inline void put(int x,int y,const char *s,int size) {
    for (auto &l:lines) if (l.x==x && l.y==y) {
        if (l.text!=s || l.size!=size) { l.text=s; l.size=size; stale=true; }
        return;
    }
    lines.push_back({x,y,size,s}); stale=true;
}
inline void erase(int y,int h) {
    lines.erase(std::remove_if(lines.begin(),lines.end(),[&](const Line &l) { return l.y>=y && l.y<y+h; }),lines.end());
    stale=true;
}
inline void act(int x,const char *name,bool on) {
    stale=true;
    for (auto &a:actions) if (abs(a.x-x)<8) { a.name=name; a.on=on; return; }
    actions.push_back({x,name,on});
}
}
inline int markIndex=-1;
inline void icon(int index,int left,int top,int pulse=0) {
    paint(left,top,24,24,[&](int x,int y) { return fx::gem(assets::icons24[index*24*24+y*24+x],pulse); });
}
constexpr int MarkX=W-27, MarkY=1;
inline void toolMark(int index,int=0,int pulse=0) {
    if (sheet::mark!=index) { sheet::mark=index; sheet::stale=true; }
    markIndex=index;
    icon(index,MarkX,MarkY,pulse);
}
inline void heading(const char *title,bool watchAction) { sheet::open(title,watchAction); markIndex=-1; }
inline void control(int x,int w,const char *name,bool selected) { sheet::act((2*x+w)*800/(2*W),name,selected); }

inline void diamond(int cx,int cy,int r,uint16_t c) {
    for (int dy=-r;dy<=r;++dy) panel.fillRect(cx-r+abs(dy),cy+dy,2*(r-abs(dy))+1,1,c);
}
inline void rule(int y,int gem) {
    panel.fillRect(4,y,W-8,1,bronze);
    panel.fillRect(4,y-1,40,2,red); panel.fillRect(W-44,y-1,40,2,red);
    diamond(W/2,y,gem+1,gold); diamond(W/2,y,gem,red);
    fx::rule={y,46,W/2-10,W/2+10,W-46,gem};
}
// Title row: a way back, where we are, and how many pages there are.
inline void titleRow(const std::string &title,int page,int pages) {
    panel.fillRect(0,0,W,HeaderH+1,black);
    for (int i=0;i<8;++i) { panel.fillRect(5+i,13-i,3,1,red); panel.fillRect(5+i,13+i,3,1,red); }
    int right=markIndex>=0?MarkX-6:W-6;
    if (markIndex>=0) icon(markIndex,MarkX,MarkY);
    if (pages>7) {
        char s[12]; snprintf(s,sizeof(s),"%d/%d",page+1,pages);
        right-=measure(assets::nav,s); text(right,3,s,assets::nav,sand); right-=8;
    } else if (pages>1) {
        for (int i=pages-1;i>=0;--i) { right-=10; diamond(right+4,14,i==page?4:2,i==page?gold:outline); }
        right-=8;
    }
    const auto &face=measure(assets::title,title.c_str())<=right-24?assets::title:assets::nav;
    text(24,(28-face.height)/2,cut(title.c_str(),face,right-24).c_str(),face,gold);
    rule(HeaderH-2,2);
}
inline void ambient(uint32_t now) {
    if (!rain::enabled || !fx::due(now)) return;
    fx::ruleTick(now);
    if (markIndex>=0) icon(markIndex,MarkX,MarkY,fx::heartbeat(now,2600));
}
#include "Carousel.h"
}
// main.cpp draws in an 800 x 480 space. Here the sheet collects it.
class ColorDisplay {
public:
    static int px(int v) { return v*W/800; }
    static int py(int v) { return v*H/480; }
    void fillScreen(uint16_t) {}
    void fillRect(int,int y,int,int h,uint16_t) { darkwatch::sheet::erase(y,h); }
    void drawRect(int,int,int,int,uint16_t) {}
    void mark(int x,int y) { darkwatch::sheet::crossX=px(x); darkwatch::sheet::crossY=py(y); darkwatch::sheet::stale=true; }
};
