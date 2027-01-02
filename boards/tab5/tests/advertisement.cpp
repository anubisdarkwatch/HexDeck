#include "../firmware/HexDeck/Advertisement.h"
#include "../firmware/HexDeck/FieldFormat.h"
#include <cassert>
#include <random>

int main() {
    const uint8_t beacon[] = {2,1,6, 3,8,'A','B', 4,9,'L','a','b',
                              5,3,0x0d,0x18,0x0f,0x18, 2,10,0xf4,
                              5,0xff,0x4c,0,0xaa,0xbb};
    auto r=adv::decode(beacon,sizeof(beacon));
    assert(r.name=="Lab");
    assert((r.lines==std::vector<std::string>{"Flags  0x06","Service UUID  180D","Service UUID  180F",
                                              "TX power  -12 dBm","Company ID  0x004C","Mfr data  AABB"}));
    const uint8_t custom[]={17,7,0xff,0xee,0xdd,0xcc,0xbb,0xaa,0x99,0x88,0x77,0x66,0x55,0x44,0x33,0x22,0x11,0};
    assert(adv::decode(custom,sizeof(custom)).lines[0]=="Service UUID  00112233-4455-6677-8899-AABBCCDDEEFF");
    const uint8_t service[]={6,0x20,0x78,0x56,0x34,0x12,0xab};
    assert((adv::decode(service,sizeof(service)).lines==std::vector<std::string>{"Service data  12345678","Data  AB"}));
    const uint8_t partial[]={4,9,'x'};
    assert(adv::decode(partial,3).lines[0]=="Incomplete advertising field");
    assert(adv::decode(nullptr,0).name.empty());
    // wigle.net lines
    using namespace field;
    const Spot here{"2027-01-02 10:20:30",29.979234,31.134201,62,4};
    assert(wigleWifi(here,"AA:BB:CC:00:11:22","Nile, \"Cafe\"",wigleLock(3,false),6,-51)=="AA:BB:CC:00:11:22,Nile_ _Cafe_,[WPA2-PSK][ESS],2027-01-02 10:20:30,6,2437,-51,29.979234,31.134201,62.0,4.0,,,WIFI");
    assert(wigleWifi(here,"AA:BB:CC:00:11:22","[Hidden]",wigleLock(0,true),149,-70)=="AA:BB:CC:00:11:22,,[WPS][ESS],2027-01-02 10:20:30,149,5745,-70,29.979234,31.134201,62.0,4.0,,,WIFI");
    const uint8_t watch[]={2,1,6,5,0xFF,0x4C,0,1,2};
    assert(wigleMaker(watch,sizeof(watch))==76 && wigleMaker(watch,3)==-1 && wigleMaker(watch,7)==-1 && wigleMaker(nullptr,0)==-1);
    assert(wigleBle(here,"C1:00:00:00:00:01","Band",-60,76)=="C1:00:00:00:00:01,Band,Misc [LE],2027-01-02 10:20:30,0,,-60,29.979234,31.134201,62.0,4.0,,76,BLE");
    auto commas=[](const std::string &s) { return std::count(s.begin(),s.end(),','); };
    assert(commas(WigleColumns)==13 && commas(wigleWifi(here,"a","b","",1,-1))==13 && commas(wigleBle(here,"a",",",-1,-1))==13);
    assert(wigleMHz(1)==2412 && wigleMHz(14)==2484 && wigleMHz(36)==5180 && wigleMHz(177)==5885 && !wigleMHz(20));
    assert(wigleSkips("Home_nomap") && !wigleSkips("nomap") && !wigleSkips("_nomap2"));
    assert(passing("5B:7E:02:94:C3:1A",true) && !passing("E1:33:70:0F:6B:92",true) && !passing("4C:11:AE:20:5D:31",false));
    assert(!strncmp(wigleHeader("2.11.0","Tab5").c_str(),"WigleWifi-1.6,appRelease=2.11.0,model=Tab5,",43) && wigleLock(99,false).empty());
    std::mt19937 rng(7);
    uint8_t data[31];
    for (int n=0;n<32;++n) for (int i=0;i<1000;++i) {
        for (auto &v:data) v=rng();
        adv::decode(data,n);
    }
}
