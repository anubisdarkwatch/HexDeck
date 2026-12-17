#include "../firmware/HexDeck/LilyGeometry.h"
#include <cassert>
#include <cstdio>
#include <vector>
#include <string>
uint32_t millis(){return 0;}
lily::Canvas panel;
#include "../firmware/HexDeck/Darkwatch.h"
using namespace lily;

static void sum(uint8_t *a,int n){
    uint16_t s=0; for(int i=0;i<n-2;i++)s+=a[i];
    a[n-2]=s; a[n-1]=s>>8;
}
int main(int argc,char **argv){
    int x,y;
    assert(!touchToCanvas(1060,0,x,y) && !touchToCanvas(0,2400,x,y));
    for(int i=0;i<6;i++){
        int u=24+199+417*(i%3),v=133+131+284*(i/3);
        int rx=(nativeW-padY-v*viewH/H)*1060/nativeW;
        int ry=(padX+u*viewW/W)*2400/nativeH;
        assert(touchToCanvas(rx,ry,x,y) && abs(x-u)<=3 && abs(y-v)<=3);
        assert(x*800/W>=12+262*(i%3) && x*800/W<265+262*(i%3));
        assert(y*480/H>=84+189*(i/3) && y*480/H<269+189*(i/3));
    }
    uint8_t conf[100]={100};conf[81]=0x32;conf[82]=0x11;conf[83]=1;
    sum(conf,sizeof(conf));assert(reportAddress(conf,100)==0x11132);
    conf[32]=200;sum(conf,100);assert(!reportAddress(conf,100));
    Touch touch;
    uint8_t packet[18]={0x80,0,1};
    packet[10]=18;packet[11]=2;packet[12]=176;packet[13]=4;
    sum(packet,8);sum(packet+8,10);
    assert(touch.parse(packet,x,y) && abs(x-640)<3 && abs(y-360)<3);
    assert(!touch.parse(packet,x,y));
    packet[2]=0;sum(packet,8);assert(!touch.parse(packet,x,y));
    packet[2]=1;sum(packet,8);packet[17]^=1;assert(!touch.parse(packet,x,y));
    packet[17]^=1;assert(touch.parse(packet,x,y));
    std::vector<uint16_t> buf(W*H),out(nativeW*nativeH);
    panel.begin(buf.data());
    auto sync=[&](uint16_t *p,size_t bytes){
        assert(p>=out.data() && p+bytes/2<=out.data()+out.size());
    };
    auto render=[&](const char *name){
        panel.flush(out.data(),sync);
        if(argc!=2)return;
        auto path=std::string(argv[1])+name+".ppm";
        FILE *fp=fopen(path.c_str(),"wb");assert(fp);
        fprintf(fp,"P6\n%d %d\n255\n",nativeH,nativeW);
        for(int j=0;j<nativeW;j++)for(int i=0;i<nativeH;i++){
            uint16_t c=out[i*nativeW+nativeW-1-j];
            fputc((c>>11)*255/31,fp);fputc(((c>>5)&63)*255/63,fp);fputc((c&31)*255/31,fp);
        }
        fclose(fp);
    };
    darkwatch::splash();render("splash");
    darkwatch::menu(true);render("menu");
    darkwatch::rain::tick(1600,false);render("rain");
    auto incremental=out;
    auto copy=buf; panel.pushImage(0,0,W,H,copy.data());
    panel.flush(out.data(),sync);assert(out==incremental);
    puts("Panel, rain, touch and report tests passed");
}
