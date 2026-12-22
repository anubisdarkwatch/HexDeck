#include "../firmware/HexDeck/Arsenal.h"
#include "../firmware/HexDeck/Pages.h"
#include <cassert>
#include <string>
#include <vector>
using namespace arsenal;
using Bytes=std::vector<uint8_t>;
static bool is(const Bytes &p,const char *name,bool away) {
    TrackerInfo t; return tracker(p.data(),p.size(),t) && !strcmp(t.name,name) && t.away==away;
}
static void put32(uint8_t *p,int32_t v) { for (int i=0;i<4;++i) p[i]=uint32_t(v)>>(8*i); }
static std::string sentence(const char *body) {
    uint8_t sum=0; for (auto p=body;*p;++p) sum^=*p;
    char s[8]; snprintf(s,8,"*%02X",sum); return std::string("$")+body+s;
}
int main() {
    // Trackers
    Bytes tag={0x1E,0xFF,0x4C,0x00,0x12,0x19,0x10}; tag.resize(31);
    assert(is(tag,"AirTag",true));
    tag[6]=0x30; assert(is(tag,"AirPods",true));
    TrackerInfo t;
    Bytes phone={0x02,0x01,0x1A,0x06,0xFF,0x4C,0x00,0x12,0x02,0x00,0x01};
    assert(!tracker(phone.data(),phone.size(),t));
    assert(is({0x02,0x01,0x06,0x04,0x16,0xED,0xFE,0x02},"Tile",false));
    assert(is({0x04,0x16,0x5A,0xFD,0x12},"Galaxy SmartTag",true));
    assert(is({0x04,0x16,0x5A,0xFD,0x15},"Galaxy SmartTag",false));
    assert(is({0x04,0x16,0xAA,0xFE,0x41},"Find Hub tag",true));
    Bytes eddystone={0x04,0x16,0xAA,0xFE,0x10};
    assert(!tracker(eddystone.data(),eddystone.size(),t));
    Bytes cut={0x1E,0xFF,0x4C};
    assert(!tracker(cut.data(),cut.size(),t) && !tracker(nullptr,0,t));

    // Remote ID over Bluetooth
    uint8_t id[25]{0x02,0x12}; memcpy(id+2,"1581F4TEST0000000001",20);
    uint8_t loc[25]{0x12,0x20|2|1,90,100};
    put32(loc+5,519000000); put32(loc+9,-1230000);
    loc[15]=uint8_t(2200); loc[16]=2200>>8;       // 100 m
    loc[17]=uint8_t(2160); loc[18]=2160>>8;       // 80 m
    uint8_t sys[25]{0x42,0}; put32(sys+2,519010000); put32(sys+6,-1240000);
    auto advert=[](const uint8_t *m) { Bytes a={0x1E,0x16,0xFA,0xFF,0x0D,7}; a.insert(a.end(),m,m+25); return a; };
    Drone d;
    for (auto m:{id,loc,sys}) {
        auto a=advert(m); assert(a.size()==31);
        auto got=bleRemoteId(a.data(),a.size()); assert(got && !memcmp(got,m,25));
        remoteId(d,got);
    }
    assert(!strcmp(d.id,"1581F4TEST0000000001") && d.type==2 && d.airborne && d.located && d.pilot);
    assert(std::fabs(d.lat-51.9)<1e-6 && std::fabs(d.lon+.123)<1e-6 && std::fabs(d.pilotLat-51.901)<1e-6);
    assert(d.heading==270 && d.speed==100*.75f+63.75f && d.alt==100 && d.height==80);
    loc[1]=0x20; loc[3]=255; put32(loc+5,0); put32(loc+9,0); remoteId(d,loc);
    assert(std::isnan(d.speed) && !d.located && d.heading==90);

    // The same messages as a pack in a beacon and in a NAN frame
    Bytes pack={0xF2,25,2}; pack.insert(pack.end(),id,id+25); pack.insert(pack.end(),sys,sys+25);
    Bytes beacon(36); beacon[0]=0x80;
    for (uint8_t b:Bytes{0,4,'t','e','s','t'}) beacon.push_back(b);
    for (int b:{0xDD,int(5+pack.size()),0xFA,0x0B,0xBC,0x0D,9}) beacon.push_back(b);
    beacon.insert(beacon.end(),pack.begin(),pack.end());
    int seen=0; auto count=[&](const uint8_t *m) { seen+=1+(m[0]>>4); };
    assert(wifiRemoteId(beacon.data(),beacon.size(),count)==2 && seen==1+5);
    for (size_t n=0;n<beacon.size();++n) wifiRemoteId(Bytes(beacon.begin(),beacon.begin()+n).data(),n,count);
    Bytes nan(24); nan[0]=0xD0;
    for (uint8_t b:Bytes{0x04,0x09,0x50,0x6F,0x9A,0x13}) nan.push_back(b);
    int length=11+pack.size();
    for (int b:{3,length&255,length>>8,0x88,0x69,0x19,0x9D,0x92,0x09,1,0,0x10,int(pack.size()+1),1}) nan.push_back(b);
    nan.insert(nan.end(),pack.begin(),pack.end());
    assert(wifiRemoteId(nan.data(),nan.size(),count)==2);
    for (size_t n=0;n<nan.size();++n) wifiRemoteId(Bytes(nan.begin(),nan.begin()+n).data(),n,count);

    // Deauthentication
    Bytes f(26); f[0]=0xC0; f[4]=0xFF; f[10]=0xAA; f[16]=0xBB; f[24]=7;
    Kick k; assert(kick(f.data(),26,k) && k.reason==7 && !k.disassoc && k.to[0]==0xFF && k.from[0]==0xAA);
    f[0]=0xA0; f[1]=0x40; assert(kick(f.data(),26,k) && k.disassoc && !k.reason);
    f[0]=0x80; assert(!kick(f.data(),26,k) && !kick(f.data(),10,k));

    // 802.15.4: data frame, short addresses, PAN compression
    Bytes z={0x41,0x88,0x05,0x62,0x1A,0xFF,0xFF,0x34,0x12,0,0};
    Mesh m; assert(mesh(z.data(),z.size(),m) && m.pan==0x1A62 && m.source==0x1234 && !m.thread);
    z[0]|=8; assert(mesh(z.data(),z.size(),m) && m.thread);
    Bytes ack={0x02,0x00,0x05,0,0}; assert(!mesh(ack.data(),5,m));

    // GPS
    Fix g;
    assert(nmea(g,sentence("GNRMC,123519.00,A,4807.038,N,01131.000,W,022.4,084.4,230326,,,A").c_str(),1000));
    assert(g.valid && std::fabs(g.lat-48.1173)<1e-4 && std::fabs(g.lon+11.516667)<1e-4);
    assert(std::fabs(g.speed-41.48f)<.05f && !strcmp(g.time,"2026-03-23 12:35:19") && current(g,5999) && !current(g,6001));
    assert(nmea(g,sentence("GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,").c_str(),1000));
    assert(g.used==8 && std::fabs(g.alt-545.4f)<.01f);
    assert(nmea(g,sentence("GPGSV,2,1,08,01,40,083,46,02,17,308,41,12,07,344,39,14,22,228,45").c_str(),5000));
    assert(g.skyCount==4 && g.sky[1].azimuth==308 && g.sky[3].snr==45);
    assert(nmea(g,sentence("GPGSV,2,1,08,01,40,083,40").c_str(),5100) && g.skyCount==4 && g.sky[0].snr==40);
    assert(!nmea(g,"$GPGGA,1*00",1000) && !nmea(g,"HXS1 HELLO",1000) && !nmea(g,"$",1000));
    assert(nmea(g,sentence("GNRMC,,V,,,,,,,,,,N").c_str(),7000) && !g.valid);
    assert(std::fabs(distance(51.5,0,51.5,.01)-692.2)<1 && std::fabs(bearing(51.5,0,51.5,.01)-90)<.1);
    assert(!strcmp(compass(359),"N") && !strcmp(compass(225),"SW"));

    // Grades
    assert(grade(0,false).letter=='F' && grade(3,false).letter=='B' && grade(3,true).letter=='C' && grade(6,true).letter=='A');
    assert(grade(2,false).letter=='D' && grade(99,false).letter=='C');
    assert(twins(0,3) && twins(3,0) && !twins(0,0) && !twins(3,6) && !twins(0,9));
    assert(range(-20)==0 && range(-120)==1);

    // Home layout: tiles stay on screen, apart, and above the tabs
    for (int p=0;p<pages::Groups;++p) for (int i=0;i<pages::groups[p].count;++i) {
        auto b=pages::box(p,i);
        assert(b.x>=0 && b.x+b.w<=800 && b.y+b.h<pages::TabY);
        assert(pages::hit(p,b.x+b.w/2,b.y+b.h/2)==pages::groups[p].tools[i].tool);
    }
    assert(pages::hit(0,2,2)==Tool::None);
    puts("Tracker, Remote ID, deauth, 802.15.4, GPS and layout tests passed.");
}
