// Draws the C5 Link screens and checks pairing, with the hardware stand-ins the
// Sunton boards use. With an argument it writes PPM files there.
#define HEXDECK_LINK_AIR
#include "../firmware/HexDeck/S3Geometry.h"
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
static uint32_t clockMs=0;
uint32_t millis() { return clockMs; }
s3::Canvas panel;
#define HEXDECK_TAG "CROWPANEL 5  /  2.4 GHz + BLE"
#include "../firmware/HexDeck/Darkwatch.h"
#include "../firmware/HexDeck/DualBand.h"
#include "../firmware/HexDeck/Ota.h"
#include "../firmware/HexDeck/Version.h"
using namespace darkwatch;
struct ColorDisplay { static int px(int v) { return v*W/800; } static int py(int v) { return v*H/480; } };
#include "../../esp32-8048s043/tests/stubs.h"
#include "label.inc" // label() cut from main.cpp by run.sh
void header(const char *t) { darkwatch::heading(t,page==Page::Detail); }
void button(int x,int width,const char *name,bool selected=false) { int left=ColorDisplay::px(x); darkwatch::control(left,ColorDisplay::px(x+width)-left,name,selected); }
namespace net { std::string note; void disconnect() {} void menu() {} }
#include "print.inc" // printAt() cut from ColorBoard.h by run.sh
#include "../firmware/HexDeck/Advertisement.h"
#include "../firmware/HexDeck/Results.h"
#include "../firmware/HexDeck/Tools.h"
#include "../firmware/HexDeck/Updater.h"
int main(int argc,char **argv) {
    std::vector<uint16_t> buf(W*H);
    panel.begin(buf.data());
    auto shoot=[&](const char *name) {
        if (argc<2) return;
        FILE *f=fopen((std::string(argv[1])+"/"+name+".ppm").c_str(),"wb"); assert(f);
        fprintf(f,"P6\n%d %d\n255\n",W,H);
        for (auto c:buf) { fputc((c>>11)*255/31,f); fputc(((c>>5)&63)*255/63,f); fputc((c&31)*255/31,f); }
        fclose(f);
    };
    const uint8_t macs[3][6]={{0x1f,0x82,0x33,0x22,0x11,0xa0},{0x9c,0x41,1,2,3,4},{0x07,0xd3,5,6,7,8}};
    namespace da=dualband::air;
    clockMs=1000000; darkwatch::rain::enabled=true;
    auto run=[&](int ms) { for (uint32_t end=clockMs+ms;clockMs<end;clockMs+=35) tools::tick(clockMs); if (!(fx::frame&1)) { tools::tick(clockMs); clockMs+=35; } };
    auto near=[&](int n) { const char *names[]={"T-Dongle","XIAO C5","DevKit"}; const int rssi[]={-42,-61,-78};
        for (int i=0;i<n;++i) { da::Seen s{}; memcpy(s.who.mac,macs[i],6); strcpy(s.who.name,names[i]); s.rssi=rssi[i]; s.at=clockMs; da::heard.put(s); } };
    tools::pairing::load(); assert(!da::slots[0].paired);
    tools::pairing::open(); run(2000); assert(da::looking); shoot("link-search");
    near(3); run(1500); assert(da::count==3); shoot("link-found");
    tools::tap(600,120); assert(da::slots[0].paired && !strcmp(da::slots[0].who.name,"T-Dongle") && prefs.kept.count("airlink")); da::slots[0].link=da::Link::Trying; run(1500); shoot("link-trying");
    da::slots[0].link=da::Link::Up; { char s[]="HXS1 HELLO T-Dongle-C5 2.7.0 2.4+5 modes names cams"; dualband::handle(s,dualband::Port::Air); } run(1500); shoot("link-up");
    da::slots[0].paired=false; da::slots[0].who={}; tools::pairing::load(); assert(da::slots[0].paired && !strcmp(da::slots[0].who.name,"T-Dongle"));       // survives a restart
    page=Page::Settings; header("SETTINGS"); toolMark(5);
    label(18,90,"Logger interval    60 seconds after each save"); label(18,140,"Watch interval     30 seconds between checks");
    label(18,190,"Motion             On: glyph rain and screen effects"); label(18,240,"Demo               Off");
    label(18,298,tools::pairing::summary()); label(18,348,"HEXDECK " HEXDECK_VERSION);
    const char *keys[]={"Logger","Watch","Motion","Demo","Touch","C5 Link","Update","Home"};
    for (int i=0;i<8;++i) button(i*100,100,keys[i],i==2 || i==5); shoot("link-settings");
    // The second one.
    da::looking=false; tools::pairing::open(); run(1500); shoot("link-room"); near(3); run(1500); assert(da::count==2); shoot("link-add");
    tools::tap(600,200); assert(da::slots[1].paired && !strcmp(da::slots[1].who.name,"XIAO C5") && prefs.kept.count("airlink2"));
    auto both=[&] { char a[]="HXS1 HELLO T-Dongle-C5 2.9.0 2.4+5 modes names cams wave fpv split", b[]="HXS1 HELLO XIAO-ESP32C5 2.9.0 2.4+5 modes names cams wave fpv split"; dualband::handle(a,dualband::Port::Air); dualband::handle(b,dualband::Port::Air2); };
    da::slots[1].link=da::Link::Up; da::slots[0].rssi=-52; da::slots[1].rssi=-68; both(); run(1500); assert(dualband::sharing()); shoot("link-two");
    tools::tap(600,120); run(700); assert(da::slots[0].paired); shoot("link-forget"); run(6000); both(); tools::tap(600,120); assert(da::slots[0].paired); tools::tap(600,120); assert(!da::slots[0].paired && da::slots[1].paired && !prefs.kept.count("airlink"));
    da::slots[0].paired=true; tools::pairing::keep(); both();
    // Signal Finder tells which of the two hears it better.
    tools::finder::target("Pharaoh 5G","A4:2B:B0:11:22:35",false,false,36,-60); run(300);
    { char a[]="HXS1 TRK -48", b[]="HXS1 TRK -71"; dualband::handle(a,dualband::Port::Air); dualband::handle(b,dualband::Port::Air2); } run(1500); assert(dualband::trackRssi==-48); shoot("link-places");
    da::slots[0].paired=true; tools::pairing::open(); tools::tap(100,450); assert(!da::slots[0].paired && !prefs.kept.count("airlink"));    // Forget
    tools::pairing::open(); tools::tap(600,450); assert(!da::looking);
    dualband::heardAt=0; tools::deauth::open(); run(2000); shoot("link-needed");
    puts("Pairing screens drawn.");
}
