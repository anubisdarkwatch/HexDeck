#pragma once
// Included inside namespace darkwatch. Lite version of the hieroglyph rain:
// 12-pixel glyphs over the splash, and down the edges of the home tiles.
namespace boot { uint16_t art(int x,int y); }     // the splash as the opening shows it so far
namespace rain {
constexpr unsigned frameMs=80;
constexpr uint16_t rainColor=0x6801;
constexpr int cell=assets::glyphSize;
constexpr unsigned columns=26, rows=17;
constexpr unsigned hidden=0x8000;     // a glyph left out because artwork is there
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
inline void column(unsigned col,int x,int top,unsigned count,unsigned frame,bool onSplash) {
    uint32_t seed=mix(col+29);
    unsigned speed=3+seed%4;
    unsigned gap=9+(seed>>5)%7;
    unsigned clock=frame+(seed>>10)%101;
    unsigned step=clock/speed;
    unsigned phase=clock%speed;
    for (unsigned r=0;r<count;++r) {
        int y=top+int(r)*(onSplash?14:13);
        unsigned age=(step+gap-r%gap)%gap;
        unsigned level=0;
        if (age<8) {
            constexpr unsigned fade[]={15,9,7,5,4,3,2,1,0};
            level=(fade[age]*(speed-phase)+fade[age+1]*phase+speed/2)/speed;
        }
        unsigned cycle=(step+gap-r%gap)/gap;
        unsigned sign=mix(seed+131*r+cycle)%assets::glyphCount;
        unsigned code=level?1+sign*16+level:0;
        if ((cache[col][r]&~hidden)==code) continue;
        cache[col][r]=code;
        int intensity=level*(onSplash?9:13);
        const auto *mask=assets::hieroglyphs+sign*cell*cell/2;
        bool clear=true;
        for (int v=0;v<cell;++v) {
            for (int u=0;u<cell;++u) {
                int i=v*cell+u;
                // Only fall through black: the artwork stays on top.
                uint16_t bg=onSplash?boot::art(x+u,y+v):black;
                if (bg!=black || (onSplash && splashPixel(x+u,y+v)!=black)) clear=false;
                unsigned amount=(alpha(mask,i)*intensity+112)/225;
                patch[i]=bg==black?blend(black,rainColor,amount):bg;
            }
        }
        if (onSplash && !clear && level) { cache[col][r]|=hidden; continue; }
        panel.pushImage(x,y,cell,cell,patch);
    }
}
// The rain at one splash pixel, for artwork that is repainted over it.
inline uint16_t at(int x,int y) {
    x-=4; y-=2;
    if (x<0 || y<0 || x%12>=cell || y%14>=cell) return black;
    unsigned col=x/12, r=y/14;
    if (col>=columns || r>=rows) return black;
    unsigned code=cache[col][r];
    if (!code || code&hidden) return black;
    const auto *mask=assets::hieroglyphs+((code-1)>>4)*cell*cell/2;
    unsigned level=(code-1)&15;
    return blend(black,rainColor,(alpha(mask,y%14*cell+x%12)*level*9+112)/225);
}
inline void draw(unsigned frame,bool onSplash) {
    if (onSplash) {
        for (unsigned c=0;c<columns;++c) column(c,4+c*12,2,rows,frame,true);
        return;
    }
    if (!homeRain) return;
    // One column on either side of each icon on the six-tile page.
    for (int tile=0;tile<6;++tile) {
        int left=6+104*(tile%3),top=41+84*(tile/3);
        column(tile*2,left+7,top+7,4,frame,false);
        column(tile*2+1,left+81,top+7,4,frame,false);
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
