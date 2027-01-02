// Host preview of the Lite screens: draws them with the real Lite drawing kit
// into 320 x 240 PPM files, and checks that the layout stays on the panel.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cassert>
#include <algorithm>
#include <string>
#include <vector>
constexpr int W=320,H=240;
static uint32_t clockMs=0;
inline uint32_t millis(){return clockMs;}
struct Panel {
    std::vector<uint16_t> fb=std::vector<uint16_t>(W*H);
    int outside=0;
    void put(int x,int y,uint16_t c){ if(x<0||y<0||x>=W||y>=H){++outside;return;} fb[y*W+x]=c; }
    void fillRect(int x,int y,int w,int h,uint16_t c){ for(int j=y;j<y+h;++j) for(int i=x;i<x+w;++i) put(i,j,c); }
    void drawRect(int x,int y,int w,int h,uint16_t c){ fillRect(x,y,w,1,c);fillRect(x,y+h-1,w,1,c);fillRect(x,y,1,h,c);fillRect(x+w-1,y,1,h,c); }
    void fillScreen(uint16_t c){ std::fill(fb.begin(),fb.end(),c); }
    void pushImage(int x,int y,int w,int h,const uint16_t *p){ for(int j=0;j<h;++j) for(int i=0;i<w;++i) put(x+i,y+j,p[j*w+i]); }
    void drawFastHLine(int x,int y,int w,uint16_t c){ fillRect(x,y,w,1,c); }
    void drawFastVLine(int x,int y,int h,uint16_t c){ fillRect(x,y,1,h,c); }
    void drawCircle(int cx,int cy,int r,uint16_t c){ for(int a=0;a<360;++a){ put(cx+r*__builtin_cos(a*0.01745),cy+r*__builtin_sin(a*0.01745),c);} }
} panel;
#include "Darkwatch.h"
#include "Advertisement.h"
#include "DualBand.h"
#include "Ota.h"
#include "Version.h"
using namespace darkwatch;
// A board with a loudspeaker: what Signal Finder would have played.
static unsigned tones=0, toneHz=0, toneEnds=0;
#define HEXDECK_TONE(hz,ms) (assert((ms)>=30 && (ms)<=60),++tones,toneHz=(hz))
#define HEXDECK_TONE_END (++toneEnds)
#include "../../esp32-8048s043/tests/stubs.h"
// label(), header() and button() as in main.cpp.
int px(int v){return v*W/800;} int py(int v){return v*H/480;}
struct ColorDisplay{static int px(int v){return v*W/800;} static int py(int v){return v*H/480;}};
#include "label.inc" // label() cut from main.cpp by run.sh
void header(const char *t){ darkwatch::heading(t,page==Page::Detail); }
void button(int x,int width,const char *name,bool selected=false){ int left=px(x); darkwatch::control(left,px(x+width)-left,name,selected); }
void menu(){}
bool chartPending=false;
#include "Results.h"
#include "ChannelMap.h"
#include "Tools.h"
#include "Updater.h"
#include "../../esp32-8048s043/tests/scenes.h"
void dump(const char *n){
    FILE *f=fopen(n,"wb"); fprintf(f,"P6\n%d %d\n255\n",W,H);
    for(auto c:panel.fb){fputc((c>>11)*255/31,f);fputc(((c>>5)&63)*255/63,f);fputc((c&31)*255/31,f);}
    fclose(f);
    assert(panel.outside==0); panel.outside=0;
}
int main(){
    const AccessPoint sample[5]={{"HomeNet","a4:2b:b0:11:22:33",-41,6,WIFI_AUTH_WPA2_PSK},{"CoffeeShop Guest Wi-Fi Extra","10:9a:dd:44:55:66",-58,1,WIFI_AUTH_OPEN},
     {"NETGEAR-5G-ext","c0:ff:ee:12:34:56",-63,11,WIFI_AUTH_WPA2_PSK},{"[Hidden]","de:ad:be:ef:00:01",-77,6,WIFI_AUTH_WPA2_PSK},{"Lab IoT","02:11:22:33:44:55",-88,3,WIFI_AUTH_WPA2_PSK}};
    std::copy(sample,sample+5,aps);
    rain::enabled=true;
    splash(); dump("splash.ppm");
    page=Page::Home;
    for(int g=0;g<pages::Groups;++g){ menu(g,true); for(unsigned t=0;t<4200;t+=35) homeTick(g,t); char n[16]; snprintf(n,16,"home%d.ppm",g); dump(n); }
    page=Page::List; count=5; focus=1; header("WI-FI SURVEY");
    label(15,72,"5 APs heard  |  1-5 of 5  |  strongest first"); surveyRows();
    button(0,160,"Home"); button(160,240,"Rescan"); button(400,200,"Prev page"); button(600,200,"Next page"); dump("list.ppm");
    bluetooth=true;
    auto &d=ble::devices[0]; strcpy(d.address,"f4:12:fa:9b:00:3c"); strcpy(d.name,"Pixel Buds Pro"); d.rssi=-52; d.randomAddress=true; d.connectable=true;
    const uint8_t p[]={2,1,6,15,9,'P','i','x','e','l',' ','B','u','d','s',' ','P','r','o',3,3,0x2c,0xfe}; memcpy(d.payload,p,sizeof(p)); d.length=sizeof(p);
    ble::devices[1]=d; strcpy(ble::devices[1].name,"[Unnamed]"); ble::devices[1].rssi=-80; count=2; focus=0;
    header("BLE EXPLORER"); label(15,72,"2 advertisers  |  1-2  |  strongest first"); surveyRows();
    button(0,160,"Home"); button(160,240,"Rescan"); button(400,200,"Prev page"); button(600,200,"Next page"); dump("ble.ppm");
    bluetooth=false; count=5;
    page=Page::Detail; header("ACCESS POINT"); toolMark(0); label(18,95,"HomeNet",3); label(18,154,"BSSID     a4:2b:b0:11:22:33");
    label(18,204,"Maker     TP-Link"); label(18,254,"Channel   6   /   2.4 GHz"); label(18,304,"Signal    -41 dBm"); label(18,354,"Security  WPA2");
    button(0,200,"Results"); button(200,200,"Find signal"); button(400,200,"Set home"); button(600,200,"Home"); dump("detail.ppm");
    page=Page::Home; header("SETTINGS"); toolMark(5);
    label(18,90,"Logger interval    60 seconds after each save"); label(18,140,"Watch interval     30 seconds between checks");
    label(18,190,"Motion             On: glyph rain and screen effects"); label(18,240,"Demo               On: all data is made up");
    label(18,298,"Real radio data is ignored and nothing is saved.");
    label(18,348,"HEXDECK Lite " HEXDECK_VERSION "  /  M5Stack CoreS3");
    button(0,114,"Logger"); button(114,114,"Watch"); button(228,114,"Motion",true); button(342,116,"Demo",true); button(458,114,"Touch"); button(572,114,"Update"); button(686,114,"Home"); dump("settings.ppm");
    header("WATCH MODE"); toolMark(3); label(18,83,"HomeNet",3); label(18,136,"Wi-Fi   a4:2b:b0:11:22:33");
    label(18,190,"ALERT: missed in 3 or more checks",3); label(18,246,"Last signal -41 dBm   |   125 s since last seen");
    label(18,293,"Channel 6   |   Changes 1   |   Previous 11"); label(18,352,"Auto on   |   14 checks   |   3 consecutive misses");
    button(0,200,"Wi-Fi target"); button(200,200,"BLE target"); button(400,200,"Pause",true); button(600,200,"Home"); dump("watch.ppm");
    header("FIELD LOGGER"); toolMark(4); label(18,82,"Round 3 saved and verified."); label(18,142,"/HEXDECK/5F3A9C21/R000003.CSV");
    label(18,198,"Last saved: 14 Wi-Fi APs   9 BLE advertisers"); label(18,252,"2 new   |   1 not seen this round");
    label(18,340,"Auto interval: 60 s after save   |   Running");
    button(0,300,"Scan + save"); button(300,280,"Auto: on",true); button(580,220,"Home"); dump("logger.ppm");
    header("NETWORK / SSID"); label(16,81,"HomeNet",2);
    const char *keys="1234567890qwertyuiopasdfghjkl-zxcvbnm.,_";
    for(int i=0;keys[i];++i){int x=(i%10)*80,y=138+(i/10)*65; panel.drawRect(px(x),py(y),px(x+80)-px(x),py(y+65)-py(y),ruby); char t[]={keys[i],0}; label(x+28,y+17,t,3);}
    button(0,160,"ABC"); button(160,160,"Space"); button(320,160,"Delete"); button(480,160,"Cancel"); button(640,160,"Next"); dump("keyboard.ppm");
    page=Page::Chart; count=5; chart(true); dump("chart.ppm");
    // Dual-band results from a C5 scanner add a 5 GHz row.
    aps[5]={"Office-5G","a4:2b:b0:11:22:34",-50,36,WIFI_AUTH_WPA2_PSK}; aps[6]={"Lab-AX","a4:2b:b0:11:22:35",-60,149,WIFI_AUTH_WPA2_PSK};
    aps[7]={"Mesh","a4:2b:b0:11:22:36",-70,100,WIFI_AUTH_WPA2_PSK};
    count=8; chart(true); dump("chart-dual.ppm");
    // The opening: nothing may land off the panel, and it must end on the full art.
    for(unsigned pace:{16u,40u,200u}) {
        boot::begin(); assert(boot::moving);
        for(uint32_t t=0;boot::tick(clockMs=t);t+=pace) {
            assert(panel.outside==0);
            if(getenv("BOOT_FRAMES") && pace==16) { char n[24]; snprintf(n,sizeof(n),"f%04d.ppm",boot::clock); dump(n); }
        }
        int wrong=0;
        for(int y=0;y<H;++y) for(int x=0;x<W;++x) {
            if((x>=32 && x<52 && y>=30 && y<43) || (x>=138 && x<156 && y>=84 && y<113)) continue; // lamp and arcs
            wrong+=panel.fb[y*W+x]!=splashPixel(x,y);
        }
        assert(!wrong);
    }
    boot::end(); clockMs=0;
    scenes([](const char *name){ dump((std::string(name)+".ppm").c_str()); });
    puts("previews ok");
}
