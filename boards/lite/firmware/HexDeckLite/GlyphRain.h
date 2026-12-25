#pragma once
// Included inside namespace darkwatch. Lite version of the hieroglyph rain:
// 12-pixel glyphs down the edges of the home tiles.
namespace rain {
constexpr unsigned frameMs=80;
constexpr uint16_t rainColor=0x6801;
constexpr int cell=assets::glyphSize;
constexpr unsigned columns=12, rows=4;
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
inline void column(unsigned col,int x,int top,unsigned count,unsigned frame) {
    uint32_t seed=mix(col+29);
    unsigned speed=3+seed%4;
    unsigned gap=9+(seed>>5)%7;
    unsigned clock=frame+(seed>>10)%101;
    unsigned step=clock/speed;
    unsigned phase=clock%speed;
    for (unsigned r=0;r<count;++r) {
        int y=top+int(r)*13;
        unsigned age=(step+gap-r%gap)%gap;
        unsigned level=0;
        if (age<8) {
            constexpr unsigned fade[]={15,9,7,5,4,3,2,1,0};
            level=(fade[age]*(speed-phase)+fade[age+1]*phase+speed/2)/speed;
        }
        unsigned cycle=(step+gap-r%gap)/gap;
        unsigned sign=mix(seed+131*r+cycle)%assets::glyphCount;
        unsigned code=level?1+sign*16+level:0;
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
    // One column on either side of each icon of a small tile.
    for (int tile=0;tile<homeTiles;++tile) {
        int left=6+104*(tile%3),top=41+84*(tile/3);
        column(tile*2,left+7,top+7,rows,frame);
        column(tile*2+1,left+81,top+7,rows,frame);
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
