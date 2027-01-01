// The firmware's Frames.h against the app's AirLink.h, WiFi.h and Radio.h: what
// one side writes, the other has to read. See run.sh.
#define HEXDECK_LINK_AIR
#include <cassert>
#include "Arduino.h"
#include "AirLink.h"
#include "Frames.h"      // copied there by run.sh
static std::vector<frames::Bytes> sent;
static double clockMs=1000;
namespace port { double now() { return clockMs; } void rest(int) {} void draw(const uint16_t*,int,int) {} void send(const uint8_t *p,size_t n) { sent.emplace_back(p,p+n); }
    std::string stored(const char*) { return ""; } void store(const char*,const std::string&) {} void save(const char*,const std::string&) {} void clock(char *to,size_t) { *to=0; } }
struct Advert { uint8_t mac[6], flags; int8_t rssi; uint8_t length, payload[31]; };
int main() {
    namespace air=dualband::air;
    auto &a=air::slots[0], &b=air::slots[1];
    auto clean=[&] { for (auto &s:air::slots) { s.paired=false; s.who={}; s.link=air::Link::Off; s.where=0; s.code=s.tries=s.lasted=s.rssi=0; } };
    // The C5 tells how its links are.
    a.paired=true; a.who={{1,2,3,4,5,0xc6},1,"T-Dongle"}; a.link=air::Link::Up; a.rssi=-50; a.tries=3; a.where='H'; a.code=0x213; a.lasted=12345;
    air::looking=true; air::count=1; air::near[0]={{{9,8,7,6,5,4},0,"DevKit"},-61,0};
    const auto status=frames::status();
    clean(); air::looking=false; air::count=0;
    airlink::status(status.data(),status.size());
    assert(a.paired && a.link==air::Link::Up && a.rssi==-50 && a.tries==3 && a.where=='H' && a.code==0x213 && a.lasted==12345 && !strcmp(a.who.name,"T-Dongle") && a.who.mac[5]==0xc6 && !b.paired);
    air::gather(uint32_t(clockMs)); assert(air::count==1 && air::near[0].rssi==-61 && !strcmp(air::near[0].who.name,"DevKit"));
    // The user pairs another one in the app; the C5 is told, and takes it.
    b.paired=true; b.who=air::near[0].who; clockMs+=5000; sent.clear();
    airlink::tick(uint32_t(clockMs),true,"");
    assert(sent.size()==1 && sent[0][0]=='p');
    airlink::status(status.data(),status.size()); assert(b.paired);           // older news does not undo it
    const auto pair=sent[0]; clean(); a.paired=true; a.who={{1,2,3,4,5,0xc6},1,"T-Dongle"};
    assert(frames::pair(pair.data(),pair.size()) && a.paired && b.paired && !strcmp(b.who.name,"DevKit") && b.who.mac[0]==9);
    assert(!frames::pair(pair.data(),pair.size()) && !frames::pair(pair.data(),pair.size()-1));
    auto twice=pair; memcpy(&twice[1+2*frames::PairSize],&twice[1],frames::PairSize); twice[1+2*frames::PairSize+9]=7;       // the same one again
    assert(!frames::pair(twice.data(),twice.size()) && !air::slots[2].paired);
    // Forgotten in the app.
    airlink::status(frames::status().data(),frames::status().size()); a.paired=false; clockMs+=5000; sent.clear(); airlink::tick(uint32_t(clockMs),true,"");
    assert(sent.size()==1 && frames::pair(sent[0].data(),sent[0].size()) && !a.paired && b.paired);
    // A survey in two parts.
    WiFi.scanNetworks(true,true,true,120); assert(WiFi.scanComplete()==WIFI_SCAN_RUNNING);
    const uint8_t m[6]={0xa4,0x2b,0xb0,1,2,3};
    frames::Bytes f{'w',0}; frames::network(f,m,36,-55,3,true,"Pharaoh 5G"); WiFi.heard(f.data(),f.size()); assert(WiFi.scanComplete()==WIFI_SCAN_RUNNING);
    f={'W',0}; frames::network(f,m,6,-70,0,false,""); frames::network(f,m,1,-71,0,false,"12345678901234567890123456789012"); WiFi.heard(f.data(),f.size());
    assert(WiFi.scanComplete()==3 && WiFi.channel(0)==36 && WiFi.RSSI(0)==-55 && WiFi.list[0].wps && !strcmp(WiFi.SSID(0).c_str(),"Pharaoh 5G") && WiFi.BSSIDstr(0).s=="A4:2B:B0:01:02:03" && WiFi.SSID(1).length()==0 && WiFi.SSID(2).length()==32);
    WiFi.scanNetworks(true,true,true,120); for (size_t n=0;n<f.size();++n) { WiFi.state=WIFI_SCAN_RUNNING; WiFi.heard(f.data(),n); }              // cut short anywhere
    f={'W',1}; WiFi.state=WIFI_SCAN_RUNNING; WiFi.heard(f.data(),2); assert(WiFi.scanComplete()==WIFI_SCAN_FAILED);
    // Adverts.
    Advert h{{1,2,3,4,5,6},3,-44,5,{4,9,'a','b','c'}};
    f={'B'}; frames::advert(f,h); h.mac[0]=7; h.flags=0; frames::advert(f,h);
    ble::start(); ble::listen([](const live::Advert&) { return true; }); ble::heard(f.data(),f.size());
    assert(ble::finish()==2 && !strcmp(ble::devices[0].name,"abc") && ble::devices[0].randomAddress && ble::devices[0].connectable && !ble::devices[1].randomAddress && ble::devices[1].rssi==-44);
    live::Advert t; assert(live::adverts.take(t) && t.random && t.length==5 && live::adverts.take(t) && t.mac[0]==7);
    for (size_t n=0;n<f.size();++n) ble::heard(f.data(),n);
    // Lines both ways.
    airlink::begin(); sent.clear(); air::send(2,"HXS1 PING\n"); assert(sent.size()==1 && sent[0][0]=='l' && sent[0][1]==2 && std::string(sent[0].begin()+2,sent[0].end())=="HXS1 PING\n");
    const uint8_t words[]={'L',0,'h','i','\n'}; airlink::words(words,5); assert(a.read()=='h' && a.read()=='i' && a.read()=='\n' && a.read()==-1);
    for (const char *bad:{"","1234567","\x01""12345678"}) assert(!frames::password(bad));
    assert(frames::password("12345678") && frames::password(std::string(63,'a').c_str()) && !frames::password(std::string(64,'a').c_str()));
    puts("portable frames ok");
}
