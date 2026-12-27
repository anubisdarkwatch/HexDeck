// Draws every screen with sample data as it is printed on the e-paper panel: 800 x
// 480, one bit per pixel. Checks that a picture without new data does not change,
// since each change costs a refresh. With an argument it writes PBM files there.
#define HEXDECK_INK
#include <cstring>
#include "../firmware/HexDeck/Ink.h"
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
static uint32_t clockMs=0;
uint32_t millis() { return clockMs; }
ink::Canvas panel;
#define HEXDECK_TAG "84% 23C 14:32"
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
#include "rows.inc"  // list geometry cut from main.cpp by run.sh
bool night=false, sound=true;
#include "../firmware/HexDeck/InkPages.h"
#include "../firmware/HexDeck/Tools.h"
#include "../firmware/HexDeck/Updater.h"
#include "../../esp32-8048s043/tests/scenes.h"
int main(int argc,char **argv) {
    std::vector<uint16_t> buf(W*H), fb(ink::nativeW*ink::nativeH);
    std::vector<uint8_t> mask(ink::FrameBytes), page1(ink::FrameBytes);
    rain::enabled=false;
    panel.begin(buf.data(),mask.data());
    night=argc>2;
    auto print=[&](uint8_t *to) { panel.flush(fb.data(),[](uint16_t*,size_t){}); ink::mono(fb.data(),panel.mask(),to,night); };
    auto shoot=[&](const char *name) {
        print(page1.data());
        // With nothing new to show, a second look must find the same picture.
        if (tools::open(page) && (strstr(name,"empty") || strstr(name,"noc5"))) {
            std::vector<uint8_t> later(ink::FrameBytes);
            for (int i=0;i<60;++i) { clockMs+=50; tools::tick(clockMs); }
            print(later.data());
            if (later!=page1) { fprintf(stderr,"%s changes by itself\n",name); assert(false); }
        }
        if (argc<2) return;
        FILE *f=fopen((std::string(argv[1])+"/"+name+".pbm").c_str(),"wb"); assert(f);
        fprintf(f,"P4\n%d %d\n",ink::nativeW,ink::nativeH);
        for (auto c:page1) fputc(uint8_t(~c),f);
        fclose(f);
    };
    asleep(); shoot("asleep"); panel.fillScreen(black); splash(); shoot("splash");
    for (int g=0;g<pages::Groups;++g) {
        menu(g,true);
        shoot(("home"+std::to_string(g)).c_str());
    }
    // The pages main.cpp draws with a network's maker and the demo switch.
    page=Page::Detail; header("ACCESS POINT"); toolMark(0); label(18,95,"Pharaoh Home",3); label(18,154,"BSSID     F4:F5:0B:5E:19:C2");
    label(18,204,"Maker     TP-Link"); label(18,254,"Channel   6   /   2.4 GHz"); label(18,304,"Signal    -41 dBm"); label(18,354,"Security  WPA2/WPA3");
    button(0,200,"Results"); button(200,200,"Find signal"); button(400,200,"Set home"); button(600,200,"Home"); shoot("detail");
    page=Page::Home; header("SETTINGS"); demo::enabled=true; settingsGrid("",60,30); demo::enabled=false; button(0,800,"Home"); shoot("settings");
    for (int i=0;i<SettingCells;++i) { auto b=settingBox(i); assert(settingAt(b.x+5,b.y+5)==(i<SettingCells-1?i:-1) && b.y+b.h<420); }
    static_assert(RowTop+Rows*RowStep<=420 && RowTall<RowStep);
    count=demo::survey(); focus=0; page=Page::List; header("WI-FI SURVEY"); label(15,72,"16 heard, 1-4 of 16, strongest first"); surveyRows();
    button(0,160,"Home"); button(160,240,"Rescan"); button(400,200,"Prev page"); button(600,200,"Next page"); shoot("list");
    count=0; page=Page::Home;
    darkwatch::demo=true; menu(1,true); shoot("home-demo"); darkwatch::demo=false;
    scenes(shoot);
    puts("Home pages and tool screens drawn.");
}
