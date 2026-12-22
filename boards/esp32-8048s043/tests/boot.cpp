// The opening, drawn the way each board draws it: nothing may land outside the
// panel, no frame may cost too much, and every light must settle on the finished
// picture. Pass a folder to also write the frames.
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#if __has_include("../firmware/HexDeck/S3Geometry.h")
#include "../firmware/HexDeck/S3Geometry.h"
namespace native=s3;
#define HEXDECK_STAGE
#elif __has_include("../firmware/HexDeck/LilyGeometry.h")
#include "../firmware/HexDeck/LilyGeometry.h"
namespace native=lily;
#define HEXDECK_STAGE
#endif
uint32_t clockMs=0;
uint32_t millis() { return clockMs; }
long written=0;
#ifdef HEXDECK_STAGE
native::Canvas panel;
struct Stage : native::Stage {
    void put(int x,int y,int w,const uint16_t *c) {
        assert(x>=0 && y>=0 && w>0 && x+w<=width && y<height);
        written+=w; native::Stage::put(x,y,w,c);
    }
} stage;
std::vector<uint16_t> canvas(W*H), frame(native::nativeW*native::nativeH);
#else
constexpr int W=1280,H=720;
std::vector<uint16_t> frame(W*H);
struct Panel {
    void pushImage(int x,int y,int w,int h,const uint16_t *c) {
        assert(x>=0 && y>=0 && x+w<=W && y+h<=H); written+=w*h;
        for (int j=0;j<h;++j) memcpy(&frame[(y+j)*W+x],c+j*w,w*2);
    }
    void fillRect(int x,int y,int w,int h,uint16_t c) {
        for (int j=std::max(0,y);j<std::min(H,y+h);++j) for (int i=std::max(0,x);i<std::min(W,x+w);++i) frame[j*W+i]=c;
    }
    void fillScreen(uint16_t c) { fillRect(0,0,W,H,c); }
} panel;
#endif
#define HEXDECK_TAG "test"
#include "../firmware/HexDeck/Darkwatch.h"
using namespace darkwatch;
uint16_t shown(int x,int y) {
#if __has_include("../firmware/HexDeck/LilyGeometry.h")
    using namespace lily;
    return frame[(x+padX)*nativeW+nativeW-1-padY-y];
#else
    return frame[y*boot::OW+x];
#endif
}
void save(const char *dir,int t) {
    char name[16]; snprintf(name,sizeof(name),"/f%04d.ppm",t);
    FILE *f=fopen((std::string(dir)+name).c_str(),"wb"); assert(f);
    fprintf(f,"P6\n%d %d\n255\n",boot::OW,boot::OH);
    for (int y=0;y<boot::OH;++y) for (int x=0;x<boot::OW;++x) {
        uint16_t c=shown(x,y); fputc((c>>11)*255/31,f); fputc(((c>>5)&63)*255/63,f); fputc((c&31)*255/31,f);
    }
    fclose(f);
}
int main(int argc,char **argv) {
    setvbuf(stdout,nullptr,_IONBF,0);
#ifdef HEXDECK_STAGE
    panel.begin(canvas.data());
    stage.source=&panel; stage.fb=frame.data(); stage.sync=[](uint16_t *p,size_t n) {
        assert(p>=frame.data() && p+n/2<=frame.data()+frame.size());
    };
#endif
    rain::enabled=true;
    for (unsigned pace:{16u,33u,45u,200u}) {
        clockMs=1000; boot::begin();
        assert(boot::moving && boot::clock==0);
        long worst=0, total=0; int last=0, frames=0;
        while (written=0, boot::tick(clockMs)) {
            assert(boot::clock-last<=boot::MostPerFrame);
            if (boot::clock!=last) {
                ++frames; total+=written; worst=std::max(worst,written);
                if (argc==2 && pace==16) save(argv[1],boot::clock);
            }
            last=boot::clock; clockMs+=pace;
        }
        assert(boot::clock>=boot::Length);
        printf("%3u ms: %d frames, %ld px each, at most %ld (%.1f%% of the panel)\n",
               pace,frames,total/frames,worst,100.*worst/(boot::OW*boot::OH));
        assert(worst<boot::OW*boot::OH/4);
        // Everything but the lamp and the flashing arcs has settled, and nothing
        // was drawn on the background.
        int wrong=0;
        for (int y=0;y<boot::OH;++y) for (int x=0;x<boot::OW;++x) {
            int ax=x*1280/boot::OW, ay=y*720/boot::OH;
            if ((ax>=128 && ax<208 && ay<48) || (ax>=552 && ax<622 && ay>=216 && ay<330)) continue;
            uint16_t is=shown(x,y), want=boot::pic[y*boot::OW+x];
            if (is!=want && ++wrong<=5) printf("artwork %d,%d is %04x, should be %04x\n",ax,ay,is,want);
        }
        if (wrong) printf("%d pixels never settled\n",wrong);
        assert(!wrong);
        boot::end();
        assert(!boot::data && !boot::pic && !boot::letters);
    }
    // Motion off: the still picture, held for a moment.
    rain::enabled=false; clockMs=0; boot::begin(); assert(!boot::moving);
    while (boot::tick(clockMs)) clockMs+=16;
    assert(clockMs>=unsigned(boot::Still) && clockMs<unsigned(boot::Still)+50);
    puts("Opening passed");
}
