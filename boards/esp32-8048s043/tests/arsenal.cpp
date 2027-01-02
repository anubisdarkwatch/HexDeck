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

    // Emergency, a failed Remote ID, and the pilot's own words
    auto status=[&](int v) { uint8_t m[25]{0x12,uint8_t(v<<4)}; remoteId(d,m); };
    status(3); assert(d.emergency && !d.airborne && !d.faulty);
    status(4); assert(d.faulty && !d.emergency);
    status(2); assert(d.airborne && !d.emergency && !d.faulty);
    uint8_t self[25]{0x32,1}; memcpy(self+2,"Low battery, landing now",23); remoteId(d,self);
    assert(!strcmp(d.text,"Low battery, landing no"));

    // Bluetooth 5: a pack too long for one report, as the controller hands it over
    Bytes many={0x0D,7,0xF2,25,9};
    for (int i=0;i<9;++i) many.insert(many.end(),i&1?self:id,(i&1?self:id)+25);
    Bytes adv={uint8_t(many.size()+3),0x16,0xFA,0xFF}; adv.insert(adv.end(),many.begin(),many.end());
    auto report=[](const Bytes &data,int type,int from) {
        Bytes e={0x3E,0,0x0D,1,uint8_t(type),uint8_t(type>>8),1,uint8_t(from),5,4,3,2,0xC1,3,3,2,127,uint8_t(-70),0,0,0,0,0,0,0,0,0,uint8_t(data.size())};
        e.insert(e.end(),data.begin(),data.end()); e[1]=e.size()-2; return e;
    };
    Joiner join; int packs=0; auto part=[&](const Bytes &e) {
        extended(e.data(),e.size(),[&](const Extended &x) {
            assert(x.random && x.rssi==-70 && x.mac[0]==0xC1 && x.sid==2);
            join.add(x,[&](const uint8_t *p,int n) { packs+=bleRemoteIds(p,n,[](const uint8_t *m) { assert(m[0]==0x02 || m[0]==0x32); }); });
        });
    };
    Bytes head(adv.begin(),adv.begin()+200),tail(adv.begin()+200,adv.end());
    part(report(head,0x20,1)); assert(!packs); part(report(tail,0,1)); assert(packs==9);
    part(report(head,0x20,1)); part(report(head,0x40,1)); part(report(tail,0,1)); assert(packs==9);   // cut short
    part(report(advert(id),0x10,2)); assert(packs==10);                                              // a Bluetooth 4 drone
    part(report(head,0x20,1)); part(report(advert(id),0x10,2)); part(report(tail,0,1)); assert(packs==20);  // in between
    auto whole=report(head,0,1);
    for (size_t n=0;n<whole.size();++n) { Bytes c(whole.begin(),whole.begin()+n); assert(!extended(c.data(),n,[](const Extended&) {})); }
    assert(!extended(Bytes{0x0E,4,1,3,0x0C,0}.data(),6,[](const Extended&) {}));

    // Roadside cameras
    assert(std::is_sorted(std::begin(cameraRadios),std::end(cameraRadios)));
    auto from=[](int type,uint32_t maker) { Bytes f(24); f[0]=type; f[10]=maker>>16; f[11]=maker>>8; f[12]=maker; return f; };
    auto more=[](Bytes f,const Bytes &x) { f.insert(f.end(),x.begin(),x.end()); return f; };
    auto sign=[](const Bytes &f) { for (size_t n=0;n<f.size();++n) cameraFrame(Bytes(f.begin(),f.begin()+n).data(),n); return cameraFrame(f.data(),f.size()); };
    auto network=[&](uint32_t maker,const char *name) {
        auto f=more(from(0x80,maker),Bytes(12)); f.push_back(0); f.push_back(strlen(name)); f.insert(f.end(),name,name+strlen(name)); return f;
    };
    Bytes search={0,0,1,4,2,4,11,22,50,4,12,18,24,36}, ends={221,7,0x50,0x6F,0x9A,0x16,3,1,3,45,2,1,2,191,1,9,221,7,0,0x50,0xF2,8,0,0,0};
    assert(sign(more(from(0x40,0xB41E52),search))==Sign::Maker);
    assert(sign(more(from(0x40,0x145AFC),search))==Sign::Search);
    assert(sign(more(more(from(0x40,0x145AFC),search),ends))==Sign::Pattern);
    assert(sign(more(more(from(0x40,0x112233),search),ends))==Sign::None);
    assert(sign(more(from(0x40,0x145AFC),{0,2,'h','i',1,1,2}))==Sign::None);          // asks for one network
    assert(sign(network(0x112233,"Flock-A1b2C3"))==Sign::Name && sign(network(0x112233,"Flock"))==Sign::Name);
    assert(sign(network(0x112233,"Flock-party"))==Sign::None && sign(network(0x112233,"Flock-Guests"))==Sign::None && sign(network(0x145AFC,"HomeNet"))==Sign::None);
    auto hint=[](const Bytes &a) { for (size_t n=0;n<a.size();++n) cameraAdvert(Bytes(a.begin(),a.begin()+n).data(),n); return cameraAdvert(a.data(),a.size()); };
    auto named=[](const char *n) { Bytes a={2,1,6,uint8_t(strlen(n)+1),9}; a.insert(a.end(),n,n+strlen(n)); return a; };
    assert(hint(named("Penguin-0123456789"))==Sign::Battery && hint(named("FS Ext Battery"))==Sign::Battery);
    assert(hint(named("0123456789"))==Sign::Serial && hint(named("Penguin-1"))==Sign::None && hint(named("01234567890"))==Sign::None);
    assert(hint({3,3,0,0x31})==Sign::Raven && hint({3,3,1,0x31})==Sign::None && hint({3,3,0x0F,0x18})==Sign::None);
    assert(hint({5,0xFF,0xC8,0x09,1,2})==Sign::Serial && hint({5,0xFF,0x4C,0,1,2})==Sign::None);
    // The looser names, on both radios.
    struct { const char *name; Sign sign; } loose[]={{"FlockCam-7",Sign::Named},{"flockcam",Sign::Named},{"PigVision",Sign::Named},{"FS-9F21",Sign::Named},{"test_flck",Sign::Named},
        {"RWLS-12",Sign::Named},{"Axon Body 3",Sign::Axon},{"AXON-X8",Sign::Axon},{"My Axon",Sign::Axon},{"WatchGuard_4RE",Sign::WatchGuard},{"AutoVu",Sign::Genetec},{"Genetec-2",Sign::Genetec},
        {"FS-Weekly",Sign::None},{"FS-9F2",Sign::None},{"fs-",Sign::None},{"Jaxon",Sign::None},{"Saxon Inn",Sign::None},{"Axonometric",Sign::None},{"My pigvision",Sign::None},{"Utility",Sign::None},{"FL",Sign::None}};
    for (auto &l:loose) { assert(sign(network(0x112233,l.name))==l.sign); assert(hint(named(l.name))==l.sign); assert(!signs[int(l.sign)].likely); }
    assert(sign(network(0x112233,"FS Ext Battery"))==Sign::Named && sign(network(0xB41E52,"FlockCam"))==Sign::Maker);
    assert(std::is_sorted(std::begin(cameraRadios),std::end(cameraRadios)) && sign(more(from(0x40,0xF8A2D6),search))==Sign::Search);
    assert(int(Sign::Serial)==7);                                    // the numbers that scanners send stay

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

    // Gadgets
    auto what=[](const Bytes &v) { return gadget(v.data(),v.size()); };
    assert(what({2,1,6,3,3,0x82,0x30})==Gadget::Flipper && what({2,1,6,5,3,0x0F,0x18,0x81,0x30})==Gadget::Flipper);
    assert(what({9,9,'F','l','i','p','p','e','r',' '})==Gadget::None && what({12,9,'F','l','i','p','p','e','r',' ','A','n','k'})==Gadget::Flipper);
    assert(what({2,1,6,5,0xFF,0xAB,0x01,2,1})==Gadget::Meta && what({3,3,0x5F,0xFD})==Gadget::Meta && what({5,0x16,0xB8,0xFE,1,2})==Gadget::Meta);
    assert(what({3,3,0x5F,0xFD,4,0xFF,0x53,0x0D,1})==Gadget::Frames && what({4,0xFF,0x53,0x0D,1,3,3,0x5F,0xFD})==Gadget::Frames);   // the surer sign wins
    assert(what({5,0xFF,0x29,0x0E,1,2})==Gadget::None && what({3,3,0x8A,0x30})==Gadget::None && what({5,0xFF,0x8E,0x05,1,2})==Gadget::None);
    assert(what({3,0xFF,0xC2,0x03})==Gadget::Snap && what(phone)==Gadget::None && what({0x04,0x16,0x5A,0xFD,0x12})==Gadget::None && what({})==Gadget::None);
    assert(what({5,0xFF,0x4C,0,0x82,0x30})==Gadget::None && what({9,3,0x82,0x30})==Gadget::None);      // the numbers elsewhere, or cut off

    assert(what({3,3,0x45,0xFE})==Gadget::Snap && what({3,0xFF,0x0C,0x06})==Gadget::Vuzix);
    // Two more signals of trackers that belong to somebody else
    { TrackerInfo t; Bytes tile{4,0x16,0x84,0xFD,2}, chipolo{4,0x16,0x65,0xFE,1}; assert(tracker(tile.data(),5,t) && !strcmp(t.name,"Tile") && tracker(chipolo.data(),5,t) && strstr(t.name,"Chipolo")); }

    // Body cameras
    {
        auto seen=[](const Bytes &v) { return cameraAdvert(v.data(),v.size()); };
        assert(seen({5,0xFF,0x4D,0x03,1,2})==Sign::Police && seen({3,3,0x81,0xFC})==Sign::Police && seen({4,0x16,0x6B,0xFE,1})==Sign::Police && seen({3,3,0x82,0xFC})==Sign::None);
        auto ap=[](std::initializer_list<int> mac,const char *name) {
            Bytes v(36); v[0]=0x80; int i=10; for (int b:mac) v[i++]=b;
            v.push_back(0); v.push_back(strlen(name)); for (const char *p=name;*p;++p) v.push_back(*p);
            return cameraFrame(v.data(),v.size());
        };
        assert(ap({0,0x25,0xDF,1,2,3},"x")==Sign::PoliceRadio && ap({0,0x1D,0x96,1,2,3},"x")==Sign::BodyMaker && ap({0xFC,1,0x9E,1,2,3},"x")==Sign::BodyMaker && ap({0,9,0xBC,1,2,3},"x")==Sign::BodyMaker);
        assert(ap({2,0,0,1,2,3},"AB3-X60A1B2C")==Sign::BodyName && ap({2,0,0,1,2,3},"AB3-X6")==Sign::None && ap({2,0,0,1,2,3},"AB5-X60A1B2C")==Sign::None && ap({2,0,0,1,2,3},"AB3-home net")==Sign::None && ap({2,0,0,1,2,3},"Nile Cafe")==Sign::None);
        assert(std::is_sorted(std::begin(bodyRadios),std::end(bodyRadios)));
        for (int i=1;i<int(Sign::Count);++i) assert(strlen(signs[i].what)>4 && strlen(signs[i].why)>4);
    }

    // Room Check: who made the radio
    {
        assert(std::is_sorted(std::begin(brandRadios),std::end(brandRadios)));
        for (size_t i=0;i<std::size(brandRadios);++i) assert((brandRadios[i]&255)<std::size(brands) && (!i || brandRadios[i]>>8!=brandRadios[i-1]>>8));
        for (size_t b=0;b<std::size(brands);++b) { bool used=false; for (uint32_t r:brandRadios) used|=(r&255)==b; assert(used); }
        auto by=[](std::initializer_list<int> m) { uint8_t a[6]{}; int i=0; for (int b:m) a[i++]=b; int b=brandOf(a); return b<0?"":brands[b].name; };
        assert(!strcmp(by({0xEC,0x71,0xDB,1,2,3}),"Reolink") && !strcmp(by({0x00,0x02,0xD1,1,2,3}),"Vivotek") && !strcmp(by({0xFC,0x9C,0x98,1,2,3}),"Arlo") && !strcmp(by({0x00,0x0E,0x58,1,2,3}),"Sonos"));
        assert(!*by({0xEE,0x71,0xDB,1,2,3}) && !*by({0,0,0,0,0,0}) && !*by({0xFC,0xFF,0xFF,1,2,3}));
        auto of=[](const Bytes &v) { int b=brandOfAdvert(v.data(),v.size()); return b<0?"":brands[b].name; };
        assert(!strcmp(of({2,1,6,3,0xFF,0x25,0x0E}),"Hikvision") && !strcmp(of({3,3,0x3A,0xFD}),"Verkada") && !strcmp(of({3,3,0xA6,0xFE}),"GoPro") && !strcmp(of({3,0xFF,0xB2,0x0F}),"PLAUD") && !strcmp(of({4,0x16,0x07,0xFE,1}),"Sonos"));
        assert(!*of({2,1,6,3,0xFF,0x4C,0}) && !*of({9,0xFF,0x25,0x0E}) && !*of({}) && !*of({0}) && !*of({2,0xFF,0x25}));
        // A camera that joined a network sends data, not beacons.
        Bytes d(40); d[0]=0x88; d[1]=0x41; d[10]=0xEC; d[11]=0x71; d[12]=0xDB; d[15]=9;
        assert(thingFrame(d.data(),40)==Thing::Camera && thingFrame(d.data(),23)==Thing::None);
        d[0]=0xB4; assert(thingFrame(d.data(),40)==Thing::None);                       // control frames may have no sender
        Bytes p(36); p[0]=0x80; uint8_t shared[]={0xDE,0xAD,0xBE,0xEF,0xDE,0xAD}; memcpy(p.data()+10,shared,6);
        assert(thingFrame(p.data(),36)==Thing::None);
        for (int b:{0,1,120,222,3,123,34,110}) p.push_back(b);
        assert(thingFrame(p.data(),p.size())==Thing::Pwnagotchi);
        for (size_t n=0;n<p.size();++n) thingFrame(Bytes(p.begin(),p.begin()+n).data(),n);
        p[15]=0xAE; assert(thingFrame(p.data(),p.size())==Thing::None);
    }

    // Floods of WPA3 logins and forged orders
    auto frame=[](int type,int from,int ap,Bytes body) { Bytes v(24); v[0]=type; v[4]=ap; v[9]=1; v[10]=from; v[15]=from*7; v[16]=ap; v[21]=1; if (from==ap) memcpy(v.data()+10,v.data()+16,6); v.insert(v.end(),body.begin(),body.end()); return v; };
    Tricks tr; Trick say; uint32_t clock=1000;
    auto hear=[&](const Bytes &v,int ch=6) { clock+=10; return tr.hear(v.data(),v.size(),ch,clock,say); };
    const Bytes commit={3,0,1,0,0,0,19,0};
    int told=0;
    for (int i=0;i<19;++i) told+=hear(frame(0xB0,i+20,9,commit));
    assert(!told && hear(frame(0xB0,60,9,commit)) && say.ploy==Ploy::Logins && say.value==20 && say.ap[0]==9);
    for (int i=0;i<100;++i) told+=hear(frame(0xB0,i,9,commit));
    assert(!told); clock+=2000; assert(hear(frame(0xB0,61,9,commit)) && say.value>100);                    // told again while it goes on
    tr.clear();
    for (int i=0;i<39;++i) told+=hear(frame(0xB0,20+i%4,9,commit));                                       // four phones trying hard
    assert(!told && hear(frame(0xB0,20,9,commit))); tr.clear();
    for (int i=0;i<200;++i) { clock+=900; told+=hear(frame(0xB0,i,9,commit)); } assert(!told);            // a busy network, a login a second
    for (int i=0;i<100;++i) told+=hear(frame(0xB0,9,9,commit))+hear(frame(0xB0,i,9,{0,0,1,0,0,0,0,0}))+hear(frame(0xB0,i,9,{3,0,2,0,0,0,0,0}));
    assert(!told);                                                                                       // answers, old logins, second messages
    auto heardAp=[&](int ap,int ch,Bytes more={}) { Bytes b(12); b[8]=100; for (int v:{0,2,int('H'),int('i'),3,1,ch}) b.push_back(v); b.insert(b.end(),more.begin(),more.end()); return frame(0x80,ap,ap,b); };
    // A real move: it counts down, goes, and is heard on the new channel.
    tr.clear(); for (int i=0;i<20;++i) assert(!hear(heardAp(9,6)));
    assert(hear(heardAp(9,6,{37,3,1,11,9})) && say.ploy==Ploy::Move && say.value==11);
    for (int c=8;c>=0;--c) assert(!hear(heardAp(9,6,{37,3,1,11,c})));
    for (int i=0;i<20;++i) assert(!hear(heardAp(9,11),11));
    // Forged while the real one goes on: with the same channel, and with ever new ones.
    for (int kind=0;kind<2;++kind) {
        tr.clear(); told=0;
        for (int i=0;i<4;++i) { hear(heardAp(9,6)); if (hear(heardAp(9,6,{37,3,1,kind?1+i:11,255})) && say.ploy==Ploy::FakeMove) ++told; }
        assert(told==1);
    }
    tr.clear(); told=0; for (int i=0;i<8;++i) if (hear(heardAp(9,6,{60,4,1,81,11,50})) && say.ploy==Ploy::FakeMove) ++told;    // no countdown, and the real one unheard
    assert(told==1);
    tr.clear(); assert(!hear(heardAp(9,6,{37,3,0,6,3})));                                                  // only its width changes
    assert(hear(frame(0xD0,9,9,{0,4,37,3,1,11,5})) && say.ploy==Ploy::Move && !hear(frame(0xD0,8,8,{4,9,0,0,0,0,0})));
    // Silence: a radar check is short, a forged one is not.
    tr.clear(); for (int i=0;i<20;++i) assert(!hear(heardAp(9,52,{40,6,1,5,30,0,0,0}),52));
    told=0; for (int i=0;i<5;++i) told+=hear(heardAp(9,6,{40,6,1,5,0xFF,0xFF,0,100})); assert(told==1 && say.ploy==Ploy::FakeQuiet && say.value==65535);
    // More access points than it remembers, and cut frames.
    for (int i=0;i<60;++i) hear(heardAp(i+1,6,{37,3,1,11,9}));
    { const auto b=heardAp(9,6,{37,3,1,11,9,40,6,1,5,9,9,9,9}); for (size_t n=0;n<b.size();++n) { Bytes part(b.begin(),b.begin()+n); tr.hear(part.data(),n,6,clock,say); part.resize(std::max<size_t>(n,1)); part[0]=0xD0; tr.hear(part.data(),n,6,clock,say); part[0]=0xB0; tr.hear(part.data(),n,6,clock,say); } }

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

    // Spoofed drones: four or more equally strong, or too strong for their place
    {
        auto drones=[](std::vector<int> rssi) { std::vector<Drone> d(rssi.size()); for (size_t i=0;i<d.size();++i) d[i].rssi=rssi[i]; return d; };
        int one=0; Fix at; at.valid=true; at.lat=48; at.lon=11;
        auto d=drones({-48,-48,-48,-51,-49,-47,-80}); assert(spoofs(d.data(),7,nullptr,one)==6 && one==6 && !d[6].spoof && d[3].spoof);
        d=drones({-58,-69,-80,-81}); assert(!spoofs(d.data(),4,nullptr,one) && !one);
        d=drones({-60,-61,-62}); assert(!spoofs(d.data(),3,nullptr,one));
        auto put=[](Drone &x,double lat) { x.located=true; x.lat=lat; x.lon=11; };
        d=drones({-50,-75}); put(d[0],48.05); put(d[1],48.01);        // 5.6 km and 1.1 km away
        assert(spoofs(d.data(),2,&at,one)==1 && d[0].spoof && !d[1].spoof && !spoofs(d.data(),2,nullptr,one));
        d=drones({-50,-52}); put(d[0],48.05); put(d[1],48.01); assert(spoofs(d.data(),2,nullptr,one)==2);  // 4.4 km apart, both close
        d=drones({-50}); put(d[0],48.0005); assert(!spoofs(d.data(),1,&at,one));
        assert(tooStrong(1000,-60) && !tooStrong(1000,-70) && !tooStrong(200,-20));
        std::vector<Drone> many(40); spoofs(many.data(),40,&at,one); assert(one==32);
    }
    // Popup adverts
    {
        auto kind=[](const Bytes &a) { for (size_t n=0;n<a.size();++n) popup(Bytes(a.begin(),a.begin()+n).data(),n); return popup(a.data(),a.size()); };
        assert(kind({2,1,6,7,0xFF,0x4C,0,0x0F,5,0xC1,3})==Popup::Apple && kind({6,0xFF,0x4C,0,0x07,0x19,1})==Popup::Apple);
        assert(kind({6,0xFF,0x4C,0,0x10,5,1})==Popup::None && kind({6,0x16,0x2C,0xFE,1,2,3})==Popup::Android && kind({5,0x16,0x2C,0xFE,0,0})==Popup::None);
        assert(kind({6,0xFF,6,0,3,0,0x80})==Popup::Windows && kind({6,0xFF,6,0,1,9,0x20})==Popup::None);
        assert(kind({7,0xFF,0x75,0,0x42,9,0x81,2})==Popup::Samsung && kind({7,0xFF,0x75,0,0x42,4,1,2})==Popup::None && kind({4,0x16,0xED,0xFE,2})==Popup::Tag);
    }
    // Crowd Alarm: rooms, streets and stations stay quiet, whatever the seed
    {
        uint32_t dice=1;
        auto roll=[&](int n) { dice=dice*1664525u+1013904223u; return int((dice>>8)%n); };
        struct Someone { uint32_t key; int rssi, every; uint32_t from, till; Popup kind; };
        auto place=[&](int seed,int residents,int perMinute,bool spam,int spamEvery,int spamRssi,bool asks,int &worst,uint32_t &firstAlarm) {
            dice=seed*7919+13;
            std::vector<Someone> all; uint32_t key=1;
            auto strength=[&] { return -45-roll(28)-roll(28); };
            for (int i=0;i<residents;++i) all.push_back({key++,strength(),200+roll(roll(4)?1800:9000),0,120000,roll(12)?Popup::None:Popup::Apple});
            for (int i=0;i<perMinute*2;++i) { uint32_t from=roll(120000); all.push_back({key++,strength(),300+roll(2500),from,from+5000+roll(30000),roll(12)?Popup::None:Popup::Apple}); }
            static Crowd c; c.start(0); worst=0; firstAlarm=0;
            for (uint32_t now=0;now<90000;now+=100) {
                for (auto &s:all) if (now>=s.from && now<s.till && roll(s.every)<100) c.hear(s.key,s.rssi-3+roll(7),s.kind,now);
                if (spam && now>=30000 && now<60000 && !(now%spamEvery)) c.hear(0x80000000u+now,spamRssi-3+roll(7),asks?Popup::Apple:Popup::None,now);
                if (!(now%300)) { c.judge(now); if (c.level>worst) worst=c.level; if (c.level==2 && !firstAlarm) firstAlarm=now; }
            }
            return c.level;
        };
        int worst, unsure=0; uint32_t at;
        for (int seed=0;seed<40;++seed) {
            place(seed,12,2,false,0,0,false,worst,at); assert(!worst);              // at home
            place(seed,60,30,false,0,0,false,worst,at); assert(!worst);             // a street
            place(seed,110,70,false,0,0,false,worst,at); assert(worst<2); unsure+=worst;   // a station
            assert(!place(seed,40,12,true,400,-50,true,worst,at) && worst==2 && at>30000 && at<37500);     // gone again by the end
            place(seed,40,12,true,700,-72,true,worst,at); assert(worst==2);         // slower and farther
            place(seed,40,12,true,200,-55,false,worst,at); assert(worst==2);        // unknown adverts, many of them
        }
        printf("Crowd Alarm: %d of 40 stations called possible, none likely.\n",unsure);
        assert(unsure<=2);
        Crowd c; c.start(0); for (int i=0;i<400;++i) c.hear(i,-50,Popup::None,100+i); c.judge(600); assert(c.count==Crowd::Max && !c.fresh && !c.level);
        c.judge(70000); assert(!c.count);
    }

    // Home layout: tiles stay on screen, apart, and above the tabs
    for (int p=0;p<pages::Groups;++p) for (int i=0;i<pages::groups[p].count;++i) {
        auto b=pages::box(p,i);
        assert(b.x>=0 && b.x+b.w<=800 && b.y+b.h<pages::TabY);
        assert(pages::hit(p,b.x+b.w/2,b.y+b.h/2)==pages::groups[p].tools[i].tool);
    }
    assert(pages::hit(0,2,2)==Tool::None);
    int tools=0; for (auto &g:pages::groups) tools+=g.count; assert(tools==int(Tool::None)-1);     // all but Settings
    assert((pages::Groups+1)*pages::TabW==800);
    char names[16];
    assert(arsenal::videoNames(5806,names,sizeof(names)) && !strcmp(names,"R5 A4 B5"));
    assert(arsenal::videoNames(5880,names,sizeof(names)) && !strncmp(names,"R7 F8 E5",8) && arsenal::videoNames(5665,names,sizeof(names)) && !strcmp(names,"E3"));
    assert(!arsenal::videoNames(5630,names,sizeof(names)) && !names[0]);
    puts("Tracker, Remote ID, deauth, 802.15.4, GPS and layout tests passed.");
}
