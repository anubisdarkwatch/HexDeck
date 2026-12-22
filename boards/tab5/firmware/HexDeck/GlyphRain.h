#pragma once
// Included inside namespace darkwatch after the splash pixel renderer.
namespace boot { uint16_t art(int x,int y); }     // the splash as the opening shows it so far
namespace rain {
constexpr unsigned frameMs=80;
// A single deep red (RGB565) keeps the leading glyphs below the icon highlights.
constexpr uint16_t rainColor=0x6801;
constexpr int cell=24;
constexpr unsigned columns=42, rows=24;
constexpr unsigned empty=0;
inline bool enabled=true, homeRain=true;
inline unsigned lastFrame=0;
inline uint32_t startTime=0;
inline uint16_t cache[columns][rows]{};
inline uint16_t patch[cell*cell];

inline uint32_t mix(uint32_t n) {
    n=(n^(n>>16))*0x7feb352du;
    n=(n^(n>>15))*0x846ca68bu;
    return n^(n>>16);
}
// Only refresh cells whose symbol or luminance has changed. Characters stay
// in place as the head crosses them, then recede into the background.
inline void column(unsigned col,int x,int top,unsigned count,unsigned frame,bool onSplash) {
    uint32_t seed=mix(col+29);
    unsigned speed=3+seed%4;
    unsigned gap=9+(seed>>5)%7;
    unsigned clock=frame+(seed>>10)%101;
    unsigned step=clock/speed;
    unsigned phase=clock%speed;
    for (unsigned r=0;r<count;++r) {
        int y=top+int(r)*(onSplash?30:27);
        if (onSplash) {
            if (x<280) continue;
            if (x>365 && y>=140 && y<354) continue;
            if (x>510 && x<1145 && y>=354 && y<454) continue;
            if (x>898 && y>=543) continue;
        }
        unsigned age=(step+gap-r%gap)%gap;
        unsigned level=0;
        if (age<8) {
            constexpr unsigned fade[]={15,9,7,5,4,3,2,1,0};
            level=(fade[age]*(speed-phase)+fade[age+1]*phase+speed/2)/speed;
        }
        unsigned cycle=(step+gap-r%gap)/gap;
        auto key=mix(seed+131*r+cycle);
        unsigned sign=key%assets::glyphCount;
        unsigned code=level?1+sign*16+level:empty;
        if (cache[col][r]==code) continue;
        cache[col][r]=code;
        int intensity=level*(onSplash?9:13);
        const auto *mask=assets::hieroglyphs+sign*cell*cell/2;
        for (int v=0;v<cell;++v) {
            for (int u=0;u<cell;++u) {
                int i=v*cell+u;
                uint16_t bg=onSplash?boot::art(x+u,y+v):black;
                unsigned amount=(alpha(mask,i)*intensity+112)/225;
                patch[i]=bg==black?blend(black,rainColor,amount):bg;
            }
        }
        panel.pushImage(x,y,cell,cell,patch);
    }
}
// The rain at one splash pixel, for artwork that is repainted over it.
inline uint16_t at(int x,int y) {
    x-=13; y-=4;
    if (x<0 || y<0 || x%30>=cell || y%30>=cell) return black;
    unsigned col=x/30, r=y/30;
    if (col>=columns || r>=rows) return black;
    unsigned code=cache[col][r];
    if (!code) return black;
    const auto *mask=assets::hieroglyphs+((code-1)>>4)*cell*cell/2;
    unsigned level=(code-1)&15;
    return blend(black,rainColor,(alpha(mask,y%30*cell+x%30)*level*9+112)/225);
}
inline void draw(unsigned frame,bool onSplash) {
    if (onSplash) {
        for (unsigned c=0;c<columns;++c) {
            column(c,13+c*30,4,rows,frame,true);
        }
        return;
    }
    if (!homeRain) return;
    // Three columns on either side of each icon on the six-tile page.
    for (int tile=0;tile<6;++tile) {
        int left=24+416*(tile%3),top=123+252*(tile/3);
        for (int k=0;k<6;++k) {
            int x=left+(k<3?18+27*k:304+27*(k-3));
            column(tile*6+k,x,top+26,6,frame,false);
        }
    }
}
inline void begin(uint32_t now,bool onSplash,bool tiles=true) {
    homeRain=tiles;
    startTime=now;
    lastFrame=0;
    memset(cache,0,sizeof(cache));
    if (enabled) draw(0,onSplash);
}
inline void tick(uint32_t now,bool onSplash) {
    if (!enabled) return;
    unsigned frame=(now-startTime)/frameMs;
    if (frame==lastFrame) return;
    lastFrame=frame;
    draw(frame,onSplash);
}
}
