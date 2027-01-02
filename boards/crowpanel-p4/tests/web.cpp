// Draws the Web UI screens, checks the QR codes against the known pattern rules,
// and the parts of WebUi.h that need no hardware. With an argument it writes PPM
// files there. tests/web_codes.py reads the codes back.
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
#include "../firmware/HexDeck/Qr.h"
#include "../firmware/HexDeck/WebUi.h"
using namespace darkwatch;
struct ColorDisplay { static int px(int v) { return v*W/800; } static int py(int v) { return v*H/480; } };
#include "../../esp32-8048s043/tests/stubs.h"
#include "label.inc" // label() cut from main.cpp by run.sh
void header(const char *t) { darkwatch::heading(t,page==Page::Detail); }
void button(int x,int width,const char *name,bool selected=false) { int left=ColorDisplay::px(x); darkwatch::control(left,ColorDisplay::px(x+width)-left,name,selected); }
#include "print.inc" // printAt() cut from ColorBoard.h by run.sh
#include "../firmware/HexDeck/Advertisement.h"
#include "../firmware/HexDeck/Results.h"
#include "../firmware/HexDeck/Tools.h"
namespace airlink { void pause() {} }
#include "../firmware/HexDeck/Updater.h"
uint32_t esp_random() { static uint32_t v=99; return v=v*1103515245+12345; }
namespace webui {
bool joins=false;
bool start() { strcpy(name,joins?"Oasis Cafe":"HEXDECK-A1B2"); strcpy(host,joins?"192.168.100.231":"192.168.4.1"); strcpy(key,"k7m2xq9r"); mode=joins?Mode::Joined:Mode::Own; return true; }
void stop() { mode=Mode::Off; }
}
#include "../firmware/HexDeck/WebScreen.h"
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
    webui::Tap t{};
    assert(webui::parse("0 719",t) && t.x==0 && t.y==719 && webui::parse("1279 0",t));
    for (const char *bad:{"","5","-1 3","1280 1","3 720","1 2 3","1 2x","a b","99999999999 1"}) assert(!webui::parse(bad,t));
    { char w[11]; uint32_t n=0; webui::word(w,10,[&] { return n+=7; }); assert(strlen(w)==10); for (char c:std::string(w)) assert(strchr("abcdefghjkmnpqrstuvwxyz23456789",c)); }
    { int x,y; webui::taps.put({5,6}); assert(!webui::next(x,y)); webui::mode=webui::Mode::Own; assert(webui::next(x,y) && x==5 && y==6 && !webui::next(x,y)); webui::mode=webui::Mode::Off; }
    qr::Code c; assert(!qr::write(std::string(54,'x').c_str(),c) && qr::write(std::string(53,'x').c_str(),c) && qr::write("",c));
    if (argc>1) {                               // many codes, for web_codes.py
        FILE *f=fopen((std::string(argv[1])+"/codes.txt").c_str(),"w"); assert(f);
        unsigned dice=11; auto random=[&] { dice=dice*1103515245+12345; return dice>>12; };
        for (int i=0;i<200;++i) {
            char pass[12],text[60]; webui::word(pass,i%2?8:10,random);
            snprintf(text,sizeof(text),i%2?"http://192.168.%u.%u/?k=%s":"WIFI:T:WPA;S:HEXDECK-%02X%02X;P:%s;;",random()&255,random()&255,pass);
            assert(qr::write(text,c)); fprintf(f,"%s\n",text);
            for (auto &row:c.dark) { for (bool d:row) fputc(d?'#':'.',f); fputc('\n',f); }
        }
        fclose(f);
    }
    clockMs=1000000; darkwatch::rain::enabled=true;
    page=Page::Settings; header("SETTINGS"); toolMark(5);
    const char *keys[]={"Logger","Watch","Motion","Demo","Touch","C5 Link","Web UI","Update","Home"};
    for (int i=0;i<9;++i) button(i*800/9,(i+1)*800/9-i*800/9,keys[i],i==2 || i==6);
    shoot("web-settings");
    webscreen::screen(); assert(page==Page::Web); shoot("web-off");
    webscreen::tap(100); assert(webui::on() && prefs.kept.count("webpass")); const std::string first=webui::pass; shoot("web-own");
    webui::seenAt=clockMs; webscreen::tick(clockMs); assert(webscreen::shownWatched); shoot("web-seen");
    clockMs+=6000; webscreen::tick(clockMs); assert(!webscreen::shownWatched);
    webscreen::tap(100); assert(!webui::on()); memset(webui::pass,0,sizeof(webui::pass));
    webui::joins=true; webscreen::tap(100); assert(first==webui::pass); shoot("web-joined");       // the password stays
    webui::stop(); webscreen::tick(clockMs); assert(!webscreen::shownOn);
    puts("Web UI screens drawn.");
}
