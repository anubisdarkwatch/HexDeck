// Draws the home pages and every 2.0 tool screen with sample data, on the
// 1280 x 720 canvas the full-size boards share. With an argument it writes
// PPM files there.
#include "../firmware/HexDeck/S3Geometry.h"
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
static uint32_t clockMs=0;
uint32_t millis() { return clockMs; }
s3::Canvas panel;
#define HEXDECK_TAG "ESP32-S3 4.3\"  /  2.4 GHz + BLE"
#include "../firmware/HexDeck/Darkwatch.h"
#include "../firmware/HexDeck/DualBand.h"
#include "../firmware/HexDeck/Ota.h"
#include "../firmware/HexDeck/Version.h"
using namespace darkwatch;
struct ColorDisplay { static int px(int v) { return v*W/800; } static int py(int v) { return v*H/480; } };
// A board with a loudspeaker: what Signal Finder would have played.
static unsigned tones=0, toneHz=0, toneEnds=0;
#define HEXDECK_TONE(hz,ms) (assert((ms)>=30 && (ms)<=60),++tones,toneHz=(hz))
#define HEXDECK_TONE_END (++toneEnds)
#include "stubs.h"
#include "label.inc" // label() cut from main.cpp by run.sh
void header(const char *t) { darkwatch::heading(t,page==Page::Detail); }
void button(int x,int width,const char *name,bool selected=false) { int left=ColorDisplay::px(x); darkwatch::control(left,ColorDisplay::px(x+width)-left,name,selected); }
#include "print.inc" // printAt() cut from ColorBoard.h by run.sh
#include "../firmware/HexDeck/Advertisement.h"
#include "../firmware/HexDeck/Results.h"
#include "../firmware/HexDeck/Tools.h"
#include "../firmware/HexDeck/Updater.h"
#include "scenes.h"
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
    for (int g=0;g<pages::Groups;++g) {
        menu(g,true);
        for (uint32_t t=0;t<4200;t+=35) homeTick(g,t);
        shoot(("home"+std::to_string(g)).c_str());
    }
    // The pages main.cpp draws with a network's maker and the demo switch.
    page=Page::Detail; header("ACCESS POINT"); toolMark(0); label(18,95,"Pharaoh Home",3); label(18,154,"BSSID     F4:F5:0B:5E:19:C2");
    label(18,204,"Maker     TP-Link"); label(18,254,"Channel   6   /   2.4 GHz"); label(18,304,"Signal    -41 dBm"); label(18,354,"Security  WPA2/WPA3");
    button(0,200,"Results"); button(200,200,"Find signal"); button(400,200,"Set home"); button(600,200,"Home"); shoot("detail");
    page=Page::Home; header("SETTINGS"); toolMark(5);
    label(18,90,"Logger interval    60 seconds after each save"); label(18,140,"Watch interval     30 seconds between checks");
    label(18,190,"Motion             On: glyph rain and screen effects"); label(18,240,"Demo               On: all data is made up");
    label(18,298,"Real radio data is ignored and nothing is saved."); label(18,348,"HEXDECK " HEXDECK_VERSION);
    button(0,114,"Logger"); button(114,114,"Watch"); button(228,114,"Motion",true); button(342,116,"Demo",true);
    button(458,114,"Touch"); button(572,114,"Update"); button(686,114,"Home"); shoot("settings");
    count=demo::survey(); focus=0; page=Page::List; header("WI-FI SURVEY"); label(15,72,"16 APs heard  |  1-5 of 16  |  strongest first"); surveyRows();
    button(0,160,"Home"); button(160,240,"Rescan"); button(400,200,"Prev page"); button(600,200,"Next page"); shoot("list");
    count=0; page=Page::Home;
    darkwatch::demo=true; menu(1,true); shoot("home-demo"); darkwatch::demo=false;
    scenes(shoot);
    puts("Home pages and tool screens drawn.");
}
