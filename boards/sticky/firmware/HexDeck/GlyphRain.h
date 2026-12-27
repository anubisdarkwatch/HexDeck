#pragma once
// Included inside namespace darkwatch. The hieroglyph rain behind the home tiles.
namespace rain {
constexpr unsigned frameMs=80;
// A single deep red (RGB565) keeps the leading glyphs below the icon highlights.
constexpr uint16_t rainColor=0x6801;
constexpr int cell=24;
constexpr unsigned columns=36, rows=6;
constexpr unsigned empty=0;
inline bool enabled=true;
inline int homeTiles=6;         // small tiles on the open home page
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
inline void column(unsigned col,int x,int top,unsigned count,unsigned frame) {
    uint32_t seed=mix(col+29);
    unsigned speed=3+seed%4;
    unsigned gap=9+(seed>>5)%7;
    unsigned clock=frame+(seed>>10)%101;
    unsigned step=clock/speed;
    unsigned phase=clock%speed;
    for (unsigned r=0;r<count;++r) {
        int y=top+int(r)*27;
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
        int intensity=level*13;
        const auto *mask=assets::hieroglyphs+sign*cell*cell/2;
        for (int i=0;i<cell*cell;++i)
            patch[i]=blend(black,rainColor,(alpha(mask,i)*intensity+112)/225);
        panel.pushImage(x,y,cell,cell,patch);
    }
}
inline void draw(unsigned frame) {
    // Three columns on either side of each icon of a small tile.
    for (int tile=0;tile<homeTiles;++tile) {
        int left=24+416*(tile%3),top=123+252*(tile/3);
        for (int k=0;k<6;++k) {
            int x=left+(k<3?18+27*k:304+27*(k-3));
            column(tile*6+k,x,top+26,rows,frame);
        }
    }
}
inline void begin(uint32_t now,int tiles=6) {
    homeTiles=tiles;
    startTime=now;
    lastFrame=0;
    memset(cache,0,sizeof(cache));
    if (enabled) draw(0);
}
inline void tick(uint32_t now) {
    if (!enabled) return;
    unsigned frame=(now-startTime)/frameMs;
    if (frame==lastFrame) return;
    lastFrame=frame;
    draw(frame);
}
}
