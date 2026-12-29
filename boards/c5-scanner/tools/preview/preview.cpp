// Render T-Dongle-C5 screen frames with made-up scan data:
//   g++ -O2 -std=c++17 -DHEXSCAN_TDONGLE -Itools/preview -Ifirmware/HexScanC5 tools/preview/preview.cpp -o OUT/preview
//   OUT/preview OUT   (writes frame-NNN.ppm at 30 fps, 9 seconds,
//   then two seconds of each listening mode)
#include "Screen.h"
#include <string>
ScanState state;
static std::string dir;
static int shot=0;
void SPIClass::writePixels(const void *,uint32_t) {
    char name[256]; snprintf(name,sizeof(name),"%s/frame-%03d.ppm",dir.c_str(),shot++);
    FILE *f=fopen(name,"wb"); fprintf(f,"P6 %d %d 255\n",screen::W,screen::H);
    for (uint16_t p:screen::fb) { uint8_t c[3]={uint8_t((p>>11)<<3),uint8_t(((p>>5)&63)<<2),uint8_t((p&31)<<3)}; fwrite(c,1,3,f); }
    fclose(f);
}
int main(int argc,char **argv) {
    dir=argc>1 ? argv[1] : ".";
    const char *names[]={"Darkwatch-5G","HomeNet","Office Mesh","","Guest","PrinterNet","Cafe 5","Lab-AX","Neighbour","IoT"};
    int chans[]={36,6,149,44,11,1,157,100,6,1};
    screen::begin(); shot=0;
    for (fakeNow=1;fakeNow<9000;fakeNow+=33) {
        if (fakeNow<4000) { state.scanning=true; state.startedAt=500; }
        else if (state.count==0) {
            state.count=34; state.seq=1; state.scanning=true; state.startedAt=fakeNow; state.lastDuration=3500;
            for (int i=0;i<state.count;++i) {
                Net &n=state.nets[i];
                n.channel=i<10 ? chans[i] : (i%3 ? 1+(i*5)%13 : screen::ch5[(i*7)%25]);
                n.rssi=-38-i*2;
                snprintf(n.ssid,sizeof(n.ssid),"%s",i<10 ? names[i] : "net");
                ++(n.channel>14 ? state.band5 : state.band24);
            }
            strcpy(state.host,"CYD 2.8"); state.hostAt=fakeNow;
        }
        screen::tick(fakeNow);
    }
    const Mode modes[]={Mode::Sniff,Mode::Drones,Mode::Zigbee,Mode::Track,Mode::Waves,Mode::Waves5,Mode::Video};
    for (Mode m:modes) {
        if (m==Mode::Video) { state.videoMhz=5806; state.videoDb=34; state.videoSure=2; state.videoLines=52; for (int i=0;i<100;++i) state.wave[i]=i>=80?0:abs(i-61)<3?42:abs(i-59)<5?30:6+(i*13)%7; }
        state.mode=m; state.alerts=m==Mode::Sniff ? 14 : 5; state.heard=1874; state.meshCount=2;
        for (uint32_t end=fakeNow+2000;fakeNow<end;fakeNow+=33) {
            state.channel=m==Mode::Zigbee ? 11+fakeNow/220%16 : m==Mode::Track ? 40 : 6;
            state.alertAt=fakeNow-fakeNow%1700; state.trackRssi=-47;
            if (m!=Mode::Video && fakeNow/66!=(fakeNow-33)/66) {
                ++state.waves;
                const int dice=int(state.waves*2654435761u>>24), at=m==Mode::Waves5?8:44, wide=m==Mode::Waves5?8:12;
                for (int i=0;i<100;++i) state.wave[i]=dice&3 && abs(i-at)<wide ? 30+dice%9+(i*7+dice)%6 : dice&4 && abs(i-80)<wide/2 ? 22+(i+dice)%5 : 5+(i*13+dice*i)%9;
            }
            for (int i=0;i<16;++i) state.level[i]=i==4 ? -46 : i==9 ? -58 : -92+i*5%17;
            screen::tick(fakeNow);
        }
    }
}
