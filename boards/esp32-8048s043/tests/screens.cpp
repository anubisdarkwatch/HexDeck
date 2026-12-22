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
#include "stubs.h"
#include "label.inc" // label() cut from main.cpp by run.sh
void header(const char *t) { darkwatch::heading(t,page==Page::Detail); }
void button(int x,int width,const char *name,bool selected=false) { int left=ColorDisplay::px(x); darkwatch::control(left,ColorDisplay::px(x+width)-left,name,selected); }
namespace net { std::string note; void disconnect() {} void menu() {} }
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
    scenes(shoot);
    puts("Home pages and tool screens drawn.");
}
