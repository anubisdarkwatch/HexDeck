#include "../firmware/HexDeck/S3Geometry.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
uint32_t millis(){return 0;}
s3::Canvas panel;
#define HEXDECK_TAG "ESP32-S3 4.3\"  /  2.4 GHz + BLE"
#include "../firmware/HexDeck/Darkwatch.h"
using namespace s3;

int main(int argc,char **argv){
    // Every panel pixel's weights cover the canvas exactly once per axis.
    for(int axis=0;axis<2;axis++){
        int src=axis?H:W, dst=axis?nativeH:nativeW;
        std::vector<unsigned> cover(src);
        for(int i=0;i<dst;i++){
            Taps t=taps(i,src,dst);
            unsigned sum=0;
            assert(t.count>=1 && t.count<=3 && t.first>=0 && t.first+t.count<=src);
            for(int k=0;k<t.count;k++){sum+=t.weight[k];cover[t.first+k]+=t.weight[k];}
            assert(sum==256);
        }
        // Each source pixel contributes dst/src of a panel pixel, within rounding.
        for(int k=0;k<src;k++)assert(std::abs(int(cover[k])-256*dst/src)<=3);
    }
    int x,y;
    assert(!touchToCanvas(800,0,800,480,x,y) && !touchToCanvas(0,480,800,480,x,y));
    assert(!touchToCanvas(0,0,0,480,x,y));
    // Home tiles: the centre of each tile maps back into the same logical tile.
    for(unsigned maxX:{800u,480u}){
        unsigned maxY=maxX==800?480:272;
        for(int g=0;g<pages::Groups;g++)for(int i=0;i<pages::groups[g].count;i++){
            auto b=pages::box(g,i);
            int u=(b.x+b.w/2)*W/800,v=(b.y+b.h/2)*H/480;
            assert(touchToCanvas(u*maxX/W,v*maxY/H,maxX,maxY,x,y));
            assert(abs(x-u)<=3 && abs(y-v)<=3);
            assert(pages::hit(g,x*800/W,y*480/H)==pages::groups[g].tools[i].tool);
        }
    }
    Touch touch;
    uint8_t point[8]={1,0x90,1,0xf0,0,0,0,0}; // x=400, y=240
    assert(!touch.parse(0x01,point,800,480,x,y));          // buffer not ready
    assert(touch.parse(0x81,point,800,480,x,y) && abs(x-640)<2 && abs(y-360)<2);
    assert(!touch.parse(0x81,point,800,480,x,y));          // held, not a new tap
    assert(!touch.parse(0x00,point,800,480,x,y) && touch.down); // idle poll keeps state
    assert(!touch.parse(0x80,point,800,480,x,y) && !touch.down); // release
    assert(!touch.parse(0x8f,point,800,480,x,y));          // invalid count
    assert(touch.parse(0x81,point,800,480,x,y));

    std::vector<uint16_t> buf(W*H),out(nativeW*nativeH);
    panel.begin(buf.data());
    auto sync=[&](uint16_t *p,size_t bytes){
        assert(p>=out.data() && p+bytes/2<=out.data()+out.size() && (p-out.data())%nativeW==0);
    };
    // Flat colours survive the filter unchanged.
    for(uint16_t c:{uint16_t(0xffff),uint16_t(0xf904),uint16_t(0x07e0),uint16_t(0x001f)}){
        panel.fillScreen(c); panel.flush(out.data(),sync);
        for(auto p:out)assert(p==c);
    }
    auto render=[&](const char *name){
        panel.flush(out.data(),sync);
        if(argc!=2)return;
        auto path=std::string(argv[1])+name+".ppm";
        FILE *fp=fopen(path.c_str(),"wb");assert(fp);
        fprintf(fp,"P6\n%d %d\n255\n",nativeW,nativeH);
        for(auto c:out){fputc((c>>11)*255/31,fp);fputc(((c>>5)&63)*255/63,fp);fputc((c&31)*255/31,fp);}
        fclose(fp);
    };
    darkwatch::splash();render("splash");
    darkwatch::menu(0,true);render("menu");
    for(int t=0;t<1600;t+=35)darkwatch::homeTick(0,t);
    render("rain");
    // Incremental updates must match a full redraw of the same canvas.
    auto incremental=out;
    auto copy=buf; panel.pushImage(0,0,W,H,copy.data());
    panel.flush(out.data(),sync);assert(out==incremental);
    darkwatch::heading("WI-FI SURVEY",true); render("heading");
    incremental=out; copy=buf; panel.pushImage(0,0,W,H,copy.data());
    panel.flush(out.data(),sync);assert(out==incremental);
    puts("Panel, scaler, rain and touch tests passed");
}
