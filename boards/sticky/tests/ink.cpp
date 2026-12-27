// The e-paper drawing layer: rotation, reversed areas, touch and refresh rules.
#include "../firmware/HexDeck/Ink.h"
#include <cassert>
#include <cstdio>
#include <vector>
using namespace ink;
static bool white(const std::vector<uint8_t> &p,int x,int y) { return p[y*Stride+x/8]>>(7-x%8)&1; }
int main() {
    std::vector<uint8_t> a(FrameBytes), b(FrameBytes), c(FrameBytes);
    for (int i=0;i<FrameBytes;++i) a[i]=uint8_t(i*37+i/100);
    turnMono(a.data(),b.data());
    for (int y=0;y<nativeH;y+=7) for (int x=0;x<nativeW;++x) assert(white(a,x,y)==white(b,nativeW-1-x,nativeH-1-y));
    turnMono(b.data(),c.data()); assert(a==c);
    std::vector<uint8_t> g(GrayBytes), h(GrayBytes);
    g[0]=0x1B; turnGray(g.data(),h.data()); assert(h[GrayBytes-1]==0xE4);

    // Dark is paper and gold is ink; a reversed area swaps them. Night swaps all.
    std::vector<uint16_t> pixels(W*H), fb(nativeW*nativeH,0x0000); std::vector<uint8_t> mask(FrameBytes);
    Canvas canvas; canvas.begin(pixels.data(),mask.data());
    canvas.fillScreen(0); assert(canvas.newPage);
    canvas.solid(160,150,640,300,0,true);
    for (int x=0;x<nativeW;++x) fb[400*nativeW+x]=fb[401*nativeW+x]=fb[402*nativeW+x]=0xFFFF;
    for (bool night:{false,true}) {
        mono(fb.data(),mask.data(),a.data(),night);
        assert(white(a,20,20)!=night && white(a,300,200)==night && white(a,300,401)==night);
        gray(fb.data(),mask.data(),g.data(),night);
        assert((g[20*Stride*2+5]==0xFF)!=night);
    }
    canvas.fillRect(160,150,640,300,0);
    for (auto m:mask) assert(!m);

    // Touch: opposite corners of the sensor are opposite corners of the picture.
    auto turn=[](unsigned rx,unsigned ry,unsigned x,unsigned y) {
        uint8_t p[5]={0,uint8_t(rx),uint8_t(rx>>8),uint8_t(ry),uint8_t(ry>>8)};
        turnPoint(p,480,800);
        assert(unsigned(p[1]|p[2]<<8)==x && unsigned(p[3]|p[4]<<8)==y);
    };
    turn(0,0,799,479); turn(480,800,0,0); turn(479,0,799,0); turn(0,799,0,479); turn(240,400,399,239);

    // Refreshes: clean at the start, after a failure and after twenty quick ones.
    Pace p;
    assert(p.choose(false)==Pace::Clean); p.done(Pace::Clean,true);
    for (int i=0;i<20;++i) { assert(p.choose(false)==Pace::Quick); p.done(Pace::Quick,true); }
    assert(p.choose(false)==Pace::Clean); p.done(Pace::Clean,true);
    p.done(Pace::Quick,false); assert(p.choose(false)==Pace::Clean);
    p.done(Pace::Clean,true); for (int i=0;i<12;++i) p.done(Pace::Quick,true);
    assert(p.choose(true)==Pace::Clean && p.choose(false)==Pace::Quick);
    assert(!Pace::due(10000,9000,5000,3000,false) && Pace::due(10000,9000,5000,3000,true));
    assert(Pace::due(10000,9900,9500,3000,false) && Pace::due(10000,7000,5000,3000,false));
    assert(!Pace::due(200000,195000,0,3000,false) && Pace::due(200000,191000,0,3000,false));
    puts("Ink, rotation, touch and refresh rules passed.");
}
