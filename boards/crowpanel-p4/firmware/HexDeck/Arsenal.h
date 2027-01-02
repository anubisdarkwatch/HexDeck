#pragma once
// Decoders behind the 2.0 tools: item trackers, drone Remote ID, Wi-Fi
// management frames, 802.15.4 headers and GPS sentences. No hardware calls,
// so tests/arsenal.cpp can feed them captured bytes. HEXDECK and the C5
// scanner share this file.
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <strings.h>

namespace arsenal {
inline uint16_t le16(const uint8_t *p) { return p[0]|(p[1]<<8); }
inline int32_t le32(const uint8_t *p) { return int32_t(uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24)); }
inline uint32_t hash(const uint8_t *p,int n) {
    uint32_t h=2166136261u;
    for (int i=0;i<n;++i) h=(h^p[i])*16777619u;
    return h;
}

// ---- Bluetooth advertising data ----
// Finds one AD structure: type 0xFF by company ID, or 0x16 by 16-bit UUID.
inline const uint8_t *field(const uint8_t *p,int size,uint8_t type,uint16_t id,int &n) {
    for (int at=0;at+1<size;) {
        int length=p[at];
        if (!length || at+1+length>size) break;
        if (p[at+1]==type && length>=3 && le16(p+at+2)==id) { n=length-3; return p+at+4; }
        at+=1+length;
    }
    return nullptr;
}

// ---- item trackers ----
struct TrackerInfo { const char *name=nullptr; bool away=false; };   // away: says it is apart from its owner
inline bool tracker(const uint8_t *p,int size,TrackerInfo &out) {
    int n;
    if (auto d=field(p,size,0xFF,0x004C,n)) {
        // Apple Find My, type 0x12. 25 bytes means away from the owner's devices.
        if (n>=3 && d[0]==0x12 && d[1]==0x19) {
            static const char *kinds[]={"Apple Find My","AirTag","Find My item","AirPods"};
            out.name=kinds[(d[2]>>4)&3]; out.away=true;
            return true;
        }
        return false;   // the two-byte form comes from anyone's iPhone or Mac
    }
    if (field(p,size,0x16,0xFEED,n) || field(p,size,0x16,0xFEEC,n) || field(p,size,0x16,0xFD84,n)) { out.name="Tile"; return true; }
    if (auto d=field(p,size,0x16,0xFD5A,n)) {
        int state=n?d[0]&7:0;
        out.name="Galaxy SmartTag"; out.away=state>=1 && state<=3;
        return true;
    }
    if (auto d=field(p,size,0x16,0xFEAA,n)) {
        // Google Find Hub uses frame types 0x40 and 0x41; other values are Eddystone beacons.
        if (n<1 || (d[0]!=0x40 && d[0]!=0x41)) return false;
        out.name="Find Hub tag"; out.away=d[0]==0x41;
        return true;
    }
    if (auto d=field(p,size,0x16,0xFCB2,n)) {
        out.name="Tracker tag"; out.away=n>=2 && !(d[1]&1);
        return true;
    }
    if (field(p,size,0x16,0xFE33,n) || field(p,size,0x16,0xFE65,n)) { out.name="Chipolo"; return true; }
    return false;
}

// ---- gadgets worth knowing about ----
// Smart glasses with a camera and Flipper Zeros, by the numbers their makers use in
// Bluetooth adverts. The list comes from ESP32 Marauder and the people it credits;
// see docs/credits.txt. "Likely" ones are used for little else.
enum class Gadget : uint8_t { None, Flipper, Frames, Meta, Snap, Vuzix, Pwnagotchi, Count };
struct GadgetInfo { const char *what, *why; bool likely; };
constexpr GadgetInfo gadgets[]={{"","",false},
    {"Flipper Zero","Its own Bluetooth ID",true},    {"Smart glasses","Ray-Ban's maker",true},
    {"Maybe glasses","Meta: could be a headset",false}, {"Maybe glasses","Snap: Spectacles?",false},
    {"Maybe glasses","Vuzix: some have cameras",false}, {"Pwnagotchi","Says so over Wi-Fi",true}};
static_assert(sizeof(gadgets)/sizeof(*gadgets)==int(Gadget::Count),"one line per gadget");
inline Gadget gadget(const uint8_t *p,int size) {
    Gadget found=Gadget::None;
    auto take=[&](Gadget g) { if (found==Gadget::None || (gadgets[int(g)].likely && !gadgets[int(found)].likely)) found=g; };
    auto service=[&](int id) {
        if (id>=0x3080 && id<=0x3083) take(Gadget::Flipper);       // the last digit is the colour of its case
        else if (id==0xFD5F || id==0xFEB7 || id==0xFEB8) take(Gadget::Meta);
        else if (id==0xFE45) take(Gadget::Snap);
    };
    for (int at=0;at+1<size;) {
        const int length=p[at], n=length-1;
        if (!length || at+1+length>size) break;
        const uint8_t *d=p+at+2;
        switch (p[at+1]) {
        case 2: case 3: for (int i=0;i+2<=n;i+=2) service(le16(d+i)); break;
        case 0x16: if (n>=2) service(le16(d)); break;
        case 8: case 9: if (n>=9 && !memcmp(d,"Flipper ",8)) take(Gadget::Flipper); break;
        case 0xFF:
            if (n<2) break;
            switch (le16(d)) {                // not 0x0E29, the BUSY Bar desk sign, nor 0x058E, headsets
            case 0x0D53: take(Gadget::Frames); break;
            case 0x01AB: take(Gadget::Meta); break;
            case 0x03C2: take(Gadget::Snap); break;
            case 0x060C: take(Gadget::Vuzix); break;
            }
            break;
        }
        at+=1+length;
    }
    return found;
}

// ---- drone Remote ID (ASTM F3411 / Open Drone ID) ----
constexpr int RidSize=25;
struct Drone {
    uint8_t mac[6]{};
    char id[21]="", op[21]="", text[24]="";       // text: what the pilot says about the flight
    uint8_t type=0, link=0;                        // link: a live::Rid::link
    bool airborne=false, located=false, pilot=false;
    bool emergency=false, faulty=false;            // faulty: its Remote ID has failed
    bool spoof=false;                              // set by spoofs()
    double lat=0,lon=0,pilotLat=0,pilotLon=0;
    float alt=NAN,height=NAN,speed=NAN,heading=NAN;
    int rssi=0;
    uint32_t seen=0;
};
inline void copyText(char *out,const uint8_t *p,int room=20) {
    int n=0;
    for (;n<room && p[n];++n) out[n]=p[n]>=32 && p[n]<127?char(p[n]):'?';
    while (n && out[n-1]==' ') --n;
    out[n]=0;
}
inline bool place(const uint8_t *p,double &lat,double &lon) {
    int32_t a=le32(p),b=le32(p+4);
    if ((!a && !b) || a>900000000 || a< -900000000 || b>1800000000 || b< -1800000000) return false;
    lat=a*1e-7; lon=b*1e-7;
    return true;
}
inline float altitude(const uint8_t *p) { uint16_t v=le16(p); return v?v*.5f-1000:NAN; }
inline void remoteId(Drone &d,const uint8_t *m) {
    switch (m[0]>>4) {
    case 0:
        if (m[1]>>4) { copyText(d.id,m+2); d.type=m[1]&15; }
        break;
    case 1: {
        int status=m[1]>>4;
        d.airborne=status==2; d.emergency=status==3; d.faulty=status==4;
        int angle=m[2]+((m[1]&2)?180:0);
        d.heading=angle<=360?angle:NAN;
        d.speed=m[3]==255?NAN:(m[1]&1)?m[3]*.75f+63.75f:m[3]*.25f;
        d.located=place(m+5,d.lat,d.lon);
        d.alt=altitude(m+15);
        if (std::isnan(d.alt)) d.alt=altitude(m+13);
        d.height=altitude(m+17);
        break; }
    case 3: copyText(d.text,m+2,23); break;
    case 4: d.pilot=place(m+2,d.pilotLat,d.pilotLon); break;
    case 5: copyText(d.op,m+2); break;
    }
}
// Calls each(message) for one message or for every message in a pack.
template<class Each> int unpack(const uint8_t *p,int n,Each each) {
    if (n<RidSize && !(n>=3 && (p[0]>>4)==15)) return 0;
    if ((p[0]>>4)!=15) { each(p); return 1; }
    int count=p[2],used=0;
    if (p[1]!=RidSize || count>9) return 0;
    for (;used<count && 3+(used+1)*RidSize<=n;++used) each(p+3+used*RidSize);
    return used;
}
// One 25-byte message from a Bluetooth 4 advert: service 0xFFFA, app code 0x0D, counter.
inline const uint8_t *bleRemoteId(const uint8_t *p,int size) {
    int n;
    auto d=field(p,size,0x16,0xFFFA,n);
    return d && n>=2+RidSize && d[0]==0x0D ? d+2 : nullptr;
}
// Bluetooth 5 adverts are longer and carry a pack behind the same start.
template<class Each> int bleRemoteIds(const uint8_t *p,int size,Each each) {
    int n;
    auto d=field(p,size,0x16,0xFFFA,n);
    return d && n>=2 && d[0]==0x0D ? unpack(d+2,n-2,each) : 0;
}

// ---- Bluetooth 5 extended adverts, as the radio controller reports them ----
struct Extended {
    uint8_t mac[6];              // display order
    bool random, legacy;         // legacy: a Bluetooth 4 advert
    uint8_t sid, more;           // more: 0 whole, 1 another part follows, 2 cut short
    int8_t rssi;
    const uint8_t *data; int n;
};
// Takes a whole HCI event, starting at its event code.
template<class Each> int extended(const uint8_t *e,int size,Each each) {
    if (size<4 || e[0]!=0x3E || e[2]!=0x0D) return 0;
    size=std::min(size,2+e[1]);
    int at=4,done=0;
    for (;done<e[3] && at+24<=size;++done) {
        const uint8_t *r=e+at;
        Extended x{};
        int type=le16(r);
        x.legacy=type&0x10; x.more=(type>>5)&3;
        x.random=r[2]&1;
        for (int i=0;i<6;++i) x.mac[i]=r[8-i];
        x.sid=r[11]; x.rssi=int8_t(r[13]);
        x.data=r+24; x.n=r[23];
        if (at+24+x.n>size) break;
        each(x);
        at+=24+x.n;
    }
    return done;
}
// Puts the parts of a long advert together, one sender at a time.
struct Joiner {
    uint8_t mac[6]{}, sid=0, data[320];
    int n=0;
    template<class Each> void add(const Extended &x,Each each) {
        bool same=n && x.sid==sid && !memcmp(x.mac,mac,6);
        if (!same && !x.more) { each(x.data,x.n); return; }
        if (!same) { memcpy(mac,x.mac,6); sid=x.sid; n=0; }
        if (x.more==2 || n+x.n>int(sizeof(data))) { n=0; return; }
        memcpy(data+n,x.data,x.n); n+=x.n;
        if (!x.more) { each(data,n); n=0; }
    }
};

// ---- 802.11 management frames ----
struct Kick { uint8_t from[6],to[6],bssid[6]; uint16_t reason; bool disassoc; };
inline bool kick(const uint8_t *f,int n,Kick &k) {
    if (n<26 || (f[0]!=0xC0 && f[0]!=0xA0)) return false;
    memcpy(k.to,f+4,6); memcpy(k.from,f+10,6); memcpy(k.bssid,f+16,6);
    // A protected frame (802.11w) carries an encrypted reason.
    k.reason=(f[1]&0x40)?0:le16(f+24);
    k.disassoc=f[0]==0xA0;
    return true;
}
// ---- other ways to throw devices off a network ----
// Three more attacks that need no password: a flood of made-up WPA3 logins, which
// keeps an access point busy, and beacons in its name that send its devices to
// another channel or tell them to be silent. Access points do give both orders
// themselves, so what counts is what only a forger does.
enum class Ploy : uint8_t { None, Logins, FakeMove, FakeQuiet, Move, Count };      // Move: an order that looks real
struct Trick { Ploy ploy=Ploy::None; uint8_t ap[6]{}; uint16_t value=0; };        // logins counted, or the channel, or the silence in ms
class Tricks {
public:
    static constexpr uint32_t Memory=12000;     // longer than one round of all channels
    static constexpr int Flood=20, Senders=8;
    // A Wi-Fi management frame without its checksum, heard on a channel. True when
    // there is something to tell, at most every two seconds for one access point.
    bool hear(const uint8_t *f,int n,int channel,uint32_t now,Trick &out) {
        if (n<30) return false;
        if (f[0]==0xB0) {
            // The first message of a WPA3 login, sent to the access point. Its answer looks the same.
            if (le16(f+24)!=3 || le16(f+26)!=1 || !memcmp(f+10,f+16,6)) return false;
            auto &a=at(f+16,now);
            if (!a.logins || now-a.loginsAt>=Memory) { a.logins=0; a.who=0; a.loginsAt=now; }     // a busy network has some all day
            if (a.logins<65535) ++a.logins;
            a.who|=1u<<(hash(f+10,6)>>27);
            if (a.logins<Flood || (a.logins<2*Flood && bits(a.who)<Senders)) return false;
            return tell(a,Ploy::Logins,a.logins,now,out);
        }
        if (f[0]==0xD0) {                        // the same orders outside a beacon
            const bool plain=f[24]==0 && f[25]==4 && n>=31 && f[26]==37 && f[27]==3;
            const bool wide=f[24]==4 && f[25]==4;
            if (!plain && !wide) return false;
            const int to=plain?f[29]:f[28];
            if (!to || to==channel) return false;
            auto &a=at(f+16,now);
            a.target=to;
            return tell(a,Ploy::Move,to,now,out);
        }
        if (f[0]!=0x80 || n<38) return false;
        int to=0, count=0, home=channel, silence=0;
        for (int i=36;i+2<=n;i+=2+f[i+1]) {
            const int length=f[i+1]; const uint8_t *e=f+i+2;
            if (i+2+length>n) break;
            if (f[i]==3 && length==1) home=e[0];
            else if (f[i]==37 && length==3) { to=e[1]; count=e[2]; }
            else if (f[i]==60 && length==4 && !to) { to=e[2]; count=e[3]; }
            else if (f[i]==40 && length==6) silence=le16(e+2);
        }
        if (to==home) to=0;                      // a change of width only
        // Real silences are shorter than the time between two beacons.
        if (silence>le16(f+32) && le16(f+32)) {
            auto &a=at(f+16,now);
            if (a.quiets<255) ++a.quiets;
            if (a.quiets>=3) return tell(a,Ploy::FakeQuiet,uint16_t(std::min(65535,silence*1024/1000)),now,out);
            return false;
        }
        if (!to) {
            // Once the order is given, the real one repeats it until it leaves. If its
            // beacons go on here without it, someone else gave it.
            auto *a=find(f+16,now);
            if (!a) return false;
            if (a->target==home) { a->target=a->clashes=a->stuck=0; return false; }      // it has moved
            a->clean=a->target!=0;
            return false;
        }
        auto &a=at(f+16,now);
        if ((a.clean || (a.target && a.target!=to)) && a.clashes<255) ++a.clashes;       // nor does it change its mind
        // The real one also counts down.
        a.stuck=a.target==to && a.countdown==count && count>1?std::min(a.stuck+1,250):0;
        a.target=to; a.countdown=count; a.clean=false;
        if (a.clashes>=2 || a.stuck>=4) return tell(a,Ploy::FakeMove,to,now,out);
        return tell(a,Ploy::Move,to,now,out);
    }
    void clear() { for (auto &a:list) a=Ap{}; }
private:
    struct Ap { uint8_t mac[6]{}; bool used=false, clean=false; uint8_t target=0,countdown=0,clashes=0,stuck=0,quiets=0; uint16_t logins=0;
                uint32_t who=0,last=0,loginsAt=0,toldAt=0; Ploy told=Ploy::None; };
    Ap list[12];
    static int bits(uint32_t v) { int n=0; for (;v;v&=v-1) ++n; return n; }
    Ap *find(const uint8_t *mac,uint32_t now) {
        for (auto &a:list) if (a.used && !memcmp(a.mac,mac,6)) return now-a.last<Memory?&a:nullptr;
        return nullptr;
    }
    Ap &at(const uint8_t *mac,uint32_t now) {
        auto *a=find(mac,now);
        if (!a) {
            a=&list[0];
            for (auto &b:list) { if (b.used && !memcmp(b.mac,mac,6)) { a=&b; break; } if (a->used && (!b.used || int32_t(b.last-a->last)<0)) a=&b; }
            *a=Ap{}; a->used=true; memcpy(a->mac,mac,6);
        }
        a->last=now;
        return *a;
    }
    static bool tell(Ap &a,Ploy p,int value,uint32_t now,Trick &out) {
        // A real-looking order is told once, a forged one for as long as it goes on.
        if (a.told!=Ploy::None && (p==Ploy::Move || (a.told!=Ploy::Move && now-a.toldAt<2000))) return false;
        a.told=p; a.toldAt=now;
        out.ploy=p; out.value=uint16_t(value); memcpy(out.ap,a.mac,6);
        return true;
    }
};
// The network name in a beacon or an answer to a phone's question, and who sent
// it. False for other frames and for hidden names. name holds 33 bytes.
inline bool announce(const uint8_t *f,int n,uint8_t *mac,char *name) {
    if (n<38 || (f[0]!=0x80 && f[0]!=0x50)) return false;
    for (int at=36;at+2<=n;at+=2+f[at+1]) {
        int length=f[at+1];
        if (at+2+length>n) return false;
        if (f[at]) continue;
        if (!length || length>32) return false;
        bool blank=true;
        for (int i=0;i<length;++i) {
            uint8_t c=f[at+2+i];
            blank&=!c;
            name[i]=c>=32 && c<127?char(c):'?';
        }
        name[length]=0;
        memcpy(mac,f+16,6);
        return !blank;
    }
    return false;
}
// Remote ID over Wi-Fi: a vendor element in beacons, or a NAN service frame.
template<class Each> int wifiRemoteId(const uint8_t *f,int n,Each each) {
    if (n<38) return 0;
    if (f[0]==0x80) {
        for (int at=36;at+2<=n;at+=2+f[at+1]) {
            int length=f[at+1];
            if (at+2+length>n) break;
            const uint8_t *e=f+at+2;
            if (f[at]==0xDD && length>=5+3 && e[0]==0xFA && e[1]==0x0B && e[2]==0xBC && e[3]==0x0D)
                return unpack(e+5,length-5,each);
        }
    } else if (f[0]==0xD0) {
        static const uint8_t nan[]={0x04,0x09,0x50,0x6F,0x9A,0x13}, service[]={0x88,0x69,0x19,0x9D,0x92,0x09};
        if (memcmp(f+24,nan,6)) return 0;
        for (int at=30;at+3<=n;) {
            int length=le16(f+at+1);
            const uint8_t *a=f+at+3;
            if (at+3+length>n) break;
            // Service ID, instance, requestor, control, info length, counter, then the pack.
            if (f[at]==3 && length>11 && !memcmp(a,service,6)) return unpack(a+11,length-11,each);
            at+=3+length;
        }
    }
    return 0;
}

// ---- roadside cameras ----
// Signs that a number-plate camera of the Flock kind, or a body camera, is near. The addresses and
// patterns come from the flock-you project and the people it credits, the looser
// names from Scout; see docs/credits.txt. "Likely" signs are specific to the maker. "Possible" ones
// also fit other devices with the same radio parts or a similar name. Scanners
// send the number of a sign, so new ones go at the end; older boards skip those.
enum class Sign : uint8_t { None, Maker, Name, Pattern, Battery, Raven, Search, Serial, Named, Axon, WatchGuard, Genetec,
                            Police, PoliceRadio, BodyName, BodyMaker, Count };
struct SignInfo { const char *what, *why; bool likely; };
constexpr SignInfo signs[]={{"","",false},
    {"Flock camera","Maker's own address",true},      {"Flock camera","Camera's network name",true},
    {"Flock camera","Known search pattern",true},     {"Camera battery","Battery's Bluetooth name",true},
    {"Raven sensor","Its Bluetooth services",true},   {"Maybe a camera","Same radio, searching",false},
    {"Maybe a camera","Battery-like Bluetooth",false},
    {"Maybe a camera","Name fits Flock",false},       {"Maybe a camera","Name says Axon",false},
    {"Maybe a camera","Name says WatchGuard",false},  {"Maybe a camera","Name says Genetec",false},
    {"Axon police gear","Its Bluetooth ID",true},     {"Axon police gear","Maker's own address",true},
    {"Maybe body camera","Name like Axon's",false},   {"Maybe body camera","Police video maker",false}};
static_assert(sizeof(signs)/sizeof(*signs)==int(Sign::Count),"one line per sign");
constexpr uint32_t cameraRadios[]={            // sorted
    0x00037F,0x00F48D,0x083A88,0x145AFC,0x14B5CD,0x24B2B9,0x385B44,0x3C71BF,0x3C9180,0x4827EA,0x5800E3,
    0x588E81,0x5C93A2,0x646E69,0x700894,0x70C94E,0x744CA1,0x803049,0x826BF2,0x9035EA,0x940853,0x943469,
    0x9C2F9D,0xA4CF12,0xB81EA4,0xB83532,0xC03532,0xD03957,0xD8F3BC,0xE00AF6,0xE04F43,0xE4AAEA,0xE8D0FC,
    0xEC1BBD,0xF082C0,0xF46ADD,0xF8A2D6};
// Registered to makers of body cameras and police car video: Utility (BodyWorn), WatchGuard
// Video, Digital Ally, Digital Barriers, Zepcam, PRO-VISION and VIEVU. Sorted.
constexpr uint32_t bodyRadios[]={0x0009BC,0x0016ED,0x001D96,0x0023BD,0x002439,0x48468D,0x9C83BF,0xFC019E};
inline bool hex(char c) { return (c>='0' && c<='9') || (c>='A' && c<='F') || (c>='a' && c<='f'); }
inline bool digits(const char *s,int n) { for (int i=0;i<n;++i) if (s[i]<'0' || s[i]>'9') return false; return !s[n]; }
// Where part, in small letters, stands in s; nullptr when it does not.
inline const char *within(const char *s,const char *part) {
    for (;*s;++s) { int i=0; while (part[i] && tolower(uint8_t(s[i]))==part[i]) ++i; if (!part[i]) return s; }
    return nullptr;
}
// Names seen at cameras, of a network or a Bluetooth device. None is certain.
inline Sign cameraName(const char *s) {
    auto starts=[s](const char *part) { return within(s,part)==s; };
    if (starts("flockcam") || starts("pigvision") || starts("rwls-") || within(s,"fs ext battery") || within(s,"flck")) return Sign::Named;
    if (starts("fs-") && strlen(s)>=7) {                    // FS-9F21, but not FS-Weekly
        const char *p=s+3;
        while (hex(*p)) ++p;
        if (!*p) return Sign::Named;
    }
    // Axon's body cameras: AB2-, AB3- or AB4- and a serial number.
    if (!strncmp(s,"AB",2) && s[2]>='2' && s[2]<='4' && s[3]=='-' && strlen(s)>=8) {
        const char *p=s+4;
        while (isupper(uint8_t(*p)) || isdigit(uint8_t(*p))) ++p;
        if (!*p) return Sign::BodyName;
    }
    if (within(s,"watchguard")) return Sign::WatchGuard;
    if (within(s,"genetec") || within(s,"autovu")) return Sign::Genetec;
    // A word of its own, so not Jaxon or Axonometric.
    for (const char *p=s;(p=within(p,"axon"));++p) if ((p==s || !isalpha(uint8_t(p[-1]))) && !isalpha(uint8_t(p[4]))) return Sign::Axon;
    return Sign::None;
}
// The run of elements these cameras end their searches with.
inline bool cameraPattern(const uint8_t *p,int n) {
    static const uint8_t first[]={221,7,0x50,0x6F,0x9A,0x16,3,1,3}, last[]={221,7,0,0x50,0xF2,8,0,0,0};
    for (int at=0;at+9<=n;++at) {
        if (memcmp(p+at,first,9)) continue;
        int i=at+9;
        for (int id:{45,191}) { if (i+2>n || p[i]!=id) return false; i+=2+p[i+1]; }
        return i+9<=n && !memcmp(p+i,last,9);
    }
    return false;
}
// A Wi-Fi management frame, without its checksum.
inline Sign cameraFrame(const uint8_t *f,int n) {
    if (n<26 || (f[0]&0x0C)) return Sign::None;
    const uint8_t *from=f+10;
    uint32_t maker=uint32_t(from[0])<<16|from[1]<<8|from[2];
    if (maker==0xB41E52) return Sign::Maker;
    if (maker==0x0025DF) return Sign::PoliceRadio;
    if (std::binary_search(std::begin(bodyRadios),std::end(bodyRadios),maker)) return Sign::BodyMaker;
    uint8_t mac[6]; char name[33];
    if (announce(f,n,mac,name)) {
        if (strncmp(name,"Flock",5) || !strncasecmp(name,"flockcam",8)) return cameraName(name);
        if (!name[5]) return Sign::Name;
        if (name[5]!='-' || strlen(name)!=12) return Sign::None;
        for (int i=6;i<12;++i) if (!hex(name[i])) return Sign::None;
        return Sign::Name;
    }
    // A search for any network at all: the name element is empty.
    if (f[0]!=0x40 || f[24] || f[25] || !std::binary_search(std::begin(cameraRadios),std::end(cameraRadios),maker)) return Sign::None;
    return cameraPattern(f+26,n-26)?Sign::Pattern:Sign::Search;
}
// A Bluetooth advert.
inline Sign cameraAdvert(const uint8_t *p,int size) {
    static const uint8_t service[16]={0x6F,0x2E,0x17,0xDF,0x14,0x18,0xE5,0x9F,0xA8,0x46,0x32,0x95,0x38,0xBB,0xCC,0xE8};
    Sign found=Sign::None;
    for (int at=0;at+1<size;) {
        int length=p[at],n=length-1;
        if (!length || at+1+length>size) break;
        const uint8_t *d=p+at+2;
        switch (p[at+1]) {
        case 8: case 9: {
            char name[32]{};
            memcpy(name,d,std::min(n,31));
            if ((!strncmp(name,"Penguin-",8) && digits(name+8,10)) || !strcmp(name,"FS Ext Battery")) return Sign::Battery;
            if (digits(name,10)) found=Sign::Serial;
            else if (Sign s=cameraName(name);s!=Sign::None) found=s;
            break; }
        case 2: case 3:
            for (int i=0;i+2<=n;i+=2) {
                int id=le16(d+i);
                if (id>=0x3100 && id<=0x3500 && !(id&0xFF)) return Sign::Raven;
                if (id==0xFC81 || id==0xFE6B || id==0xFE6C) return Sign::Police;
            }
            break;
        case 0x16: if (n>=2) { int id=le16(d); if (id==0xFC81 || id==0xFE6B || id==0xFE6C) return Sign::Police; } break;
        case 6: case 7:
            for (int i=0;i+16<=n;i+=16) if (!memcmp(d+i,service,16)) return Sign::Battery;
            break;
        case 0xFF:
            if (n>=2 && le16(d)==0x034D) return Sign::Police;       // Taser, now Axon
            if (n>=2 && le16(d)==0x09C8) found=Sign::Serial;
            break;
        }
        at+=1+length;
    }
    return found;
}

// ---- what may watch or listen in a room ----
// Cameras, microphones and the like by who made their radio. The prefixes are those the
// public IEEE list has for these makers, the Bluetooth numbers those of the Bluetooth
// SIG. "Maybe" ones come from makers who sell much else too. Scanners send the number
// of a thing, so new ones go at the end.
enum class Thing : uint8_t { None, Camera, MaybeCamera, Speaker, Recorder, Pwnagotchi, MaybeGlasses, Glasses, Tracker, Count };
struct Brand { const char *name; Thing thing; };
constexpr Brand brands[]={
    {"Hikvision",Thing::Camera},{"Dahua",Thing::Camera},{"EZVIZ",Thing::Camera},{"Uniview",Thing::Camera},
    {"Tiandy",Thing::Camera},{"Reolink",Thing::Camera},{"Amcrest",Thing::Camera},{"Lorex",Thing::Camera},
    {"Swann",Thing::Camera},{"Arlo",Thing::Camera},{"Ring",Thing::Camera},{"Blink",Thing::Camera},
    {"Axis",Thing::Camera},{"Hanwha",Thing::Camera},{"Vivotek",Thing::Camera},{"Verkada",Thing::Camera},
    {"Avigilon",Thing::Camera},{"GeoVision",Thing::Camera},{"Mobotix",Thing::Camera},{"Night Owl",Thing::Camera},
    {"Zmodo",Thing::Camera},{"i-PRO",Thing::Camera},{"Yi",Thing::Camera},{"GoPro",Thing::Camera},
    {"Insta360",Thing::Camera},{"Wyze",Thing::MaybeCamera},{"Nest",Thing::MaybeCamera},{"Imilab",Thing::MaybeCamera},
    {"Netatmo",Thing::MaybeCamera},{"Bosch Security",Thing::MaybeCamera},{"Tuya",Thing::MaybeCamera},{"Sonos",Thing::Speaker},
    {"PLAUD",Thing::Recorder},{"Luxottica",Thing::MaybeGlasses},{"Snap",Thing::MaybeGlasses},{"Vuzix",Thing::MaybeGlasses}};
constexpr uint32_t brandRadios[]={             // the prefix, then the number of its brand; sorted
    0x0001311D,0x0002D10E,0x0003C512,0x0004631D,0x000E581F,0x0013E211,0x001F5407,0x00337A1E,0x00408C0C,0x00651E06,0x00B4630A,
    0x00BC9900,0x04031200,0x04416917,0x04574717,0x045C0614,0x04EECD00,0x083BC100,0x0853B102,0x08541100,0x08A18900,0x08CC8100,
    0x08EDED01,0x0C75D200,0x0CA64C02,0x1012FB00,0x105A171E,0x10D5611E,0x14A78B01,0x14BA8803,0x1868CB00,0x1869D81E,0x187F880A,
    0x18802500,0x18B4301A,0x18DE501E,0x1C90FF1E,0x202C0501,0x20BBBC02,0x20F1B21E,0x240F9B00,0x2428FD00,0x242BD60A,0x2432AE00,
    0x24484500,0x24526A01,0x2474F717,0x24B10500,0x2857BE00,0x2C1DBB1E,0x2CA59C00,0x2CAA8E19,0x2CB4711E,0x30487D1E,0x30DDAA01,
    0x34096200,0x343EA40A,0x347E5C1F,0x34C6DD02,0x381F8D1E,0x382CE51E,0x38420B1F,0x38471221,0x38A5C91E,0x38AF2901,0x38F25D02,
    0x3C0B591E,0x3C1BF800,0x3CA0700B,0x3CDA6D04,0x3CE36B01,0x3CEF8C01,0x40123301,0x407AA401,0x40ACBF00,0x40B57000,0x4419B600,
    0x4447CC00,0x44A64200,0x44B4230D,0x48626409,0x48785B00,0x48A6B81F,0x48EA6303,0x4C11BF01,0x4C1F8600,0x4C62DF00,0x4C99E801,
    0x4CA9191E,0x4CBD8F00,0x4CF5DC00,0x508A061E,0x508BB91E,0x50E4670A,0x50E53800,0x542A1B1F,0x542B5713,0x548C8100,0x54C41500,
    0x54D60D02,0x54E0190A,0x5803FB00,0x5850ED00,0x5870C616,0x588FCF02,0x5C345B00,0x5C475E0A,0x5CAAFD1F,0x5CF51A01,0x607EA41B,
    0x6099D123,0x60F6201F,0x6416661A,0x64244D02,0x649A630A,0x64DB8B00,0x64F2FB02,0x64FD2901,0x68572D1E,0x686DBC00,0x6C1C7101,
    0x6CF17E03,0x701AD510,0x7089761E,0x70AD430B,0x70EE501C,0x7413480B,0x743FC200,0x74AB930B,0x74C92901,0x74CA601F,0x7828CA1F,
    0x78A6A002,0x78C1AE02,0x78DF721B,0x7C78B219,0x7CF6661E,0x80482C19,0x80489F00,0x804AF21F,0x80647C1E,0x807C6200,0x80AA1C21,
    0x80BEAF00,0x80F5AE00,0x84945900,0x849A4000,0x84E3421E,0x88263F03,0x88DE3900,0x8C1D550D,0x8C22D200,0x8CE74800,0x8CE9B401,
    0x9002A901,0x90486C0A,0x949F3E1F,0x94E1AC00,0x94EC1302,0x94F8271B,0x98594921,0x988B0A00,0x989DE500,0x98A40E22,0x98DA9223,
    0x98DF8200,0x98F11200,0x98F9CC01,0x9C06CF20,0x9C146301,0x9C76130A,0x9C8ECD06,0xA0603206,0xA092081E,0xA0BD1D01,0xA0FF0C00,
    0xA4116209,0xA4143700,0xA4290200,0xA44BD900,0xA4A45900,0xA4D5C200,0xA880551E,0xA8AB181E,0xA8CA8701,0xA8DDBC1E,0xAC04AA17,
    0xAC1C2602,0xAC9FC30A,0xACB92F00,0xACCB5100,0xACCC8E0C,0xACF8781E,0xB0FF0D00,0xB4101C1B,0xB44C3B01,0xB4717E00,0xB4A38200,
    0xB8060D1E,0xB888801B,0xB8A44F0C,0xB8E9371F,0xBC297800,0xBC325F01,0xBC351E1E,0xBC516C04,0xBC51FE08,0xBC5E3300,0xBC9B5E00,
    0xBCAD2800,0xBCBAC200,0xC0395A01,0xC0517E00,0xC056E300,0xC06DED00,0xC0F8531E,0xC42F9000,0xC438751F,0xC4790503,0xC482E11E,
    0xC4AAC401,0xC4DBAD0A,0xC819D80B,0xC8A70200,0xCC13F300,0xCC3BFB0A,0xCC8CBF1E,0xD032E71E,0xD03F2719,0xD082E81E,0xD082EB1E,
    0xD42DC515,0xD4326017,0xD4430E01,0xD4A6511E,0xD4D91917,0xD4E85300,0xD81F121E,0xD8968517,0xD8C80C1E,0xD8D6681E,0xD8FC921E,
    0xDC07F800,0xDCD26A00,0xE02EFE01,0xE0508B01,0xE0A7000F,0xE0BAAD00,0xE0CA3C00,0xE0DF1300,0xE4246C01,0xE430220D,0xE4AEE41E,
    0xE4D58B00,0xE4E66C04,0xE827250C,0xE8A0ED00,0xEC71DB05,0xEC97E002,0xECA97100,0xECC89C00,0xF0558218,0xF074C10B,0xF0C88B19,
    0xF0F6C11F,0xF4701802,0xF4B1C201,0xF4DD9E17,0xF8172D1E,0xF84DFC00,0xF85C241F,0xF8CE0701,0xFC242202,0xFC3CD71E,0xFC5F4901,
    0xFC671F1E,0xFC9C9809,0xFC9FFD00,0xFCB69D01};
// The brand of an address, or -1. An address that the device made up has none.
inline int brandOf(const uint8_t *mac) {
    if (mac[0]&3) return -1;
    const uint32_t key=uint32_t(mac[0])<<24|uint32_t(mac[1])<<16|uint32_t(mac[2])<<8;
    auto at=std::lower_bound(std::begin(brandRadios),std::end(brandRadios),key);
    return at!=std::end(brandRadios) && (*at&0xFFFFFF00u)==key?int(*at&255):-1;
}
inline int brandOfCompany(int id) {
    switch (id) {
        case 0x0C19: return 9;
        case 0x0E25: return 0;
        case 0x05A1: return 22;
        case 0x02F2: return 23;
        case 0x0D5B: return 12;
        case 0x10D7: return 24;
        case 0x05A7: return 31;
        case 0x0FB2: return 32;
        default: return -1;
    }
}
inline int brandOfService(int id) {
    switch (id) {
        case 0xFD3A: case 0xFD3B: case 0xFC2C: return 15;
        case 0xFEA5: case 0xFEA6: return 23;
        case 0xFC2D: case 0xFC2E: case 0xFC2F: case 0xFC30: return 24;
        case 0xFE07: return 31;
        default: return -1;
    }
}
inline int brandOfAdvert(const uint8_t *p,int size) {
    for (int at=0;at+1<size;) {
        const int length=p[at], n=length-1;
        if (!length || at+1+length>size) break;
        const uint8_t *d=p+at+2;
        int b=-1;
        switch (p[at+1]) {
        case 2: case 3: for (int i=0;i+2<=n && b<0;i+=2) b=brandOfService(le16(d+i)); break;
        case 0x16: if (n>=2) b=brandOfService(le16(d)); break;
        case 0xFF: if (n>=2) b=brandOfCompany(le16(d)); break;
        }
        if (b>=0) return b;
        at+=1+length;
    }
    return -1;
}
// A Pwnagotchi tells others of its kind about itself: beacons from an address all of
// them share, with its words in element 222 (pwngrid, wifi/defines.go).
inline bool pwnagotchi(const uint8_t *f,int n) {
    static const uint8_t shared[6]={0xDE,0xAD,0xBE,0xEF,0xDE,0xAD};
    if (n<38 || f[0]!=0x80 || memcmp(f+10,shared,6)) return false;
    for (int at=36;at+2<=n;at+=2+f[at+1]) if (f[at]==222) return true;
    return false;
}
// What sent a Wi-Fi frame: a management or data frame, without its checksum.
inline Thing thingFrame(const uint8_t *f,int n) {
    if (n<24 || (f[0]&3) || (f[0]&0x0C)==4) return Thing::None;
    if (pwnagotchi(f,n)) return Thing::Pwnagotchi;
    const int b=brandOf(f+10);
    return b<0?Thing::None:brands[b].thing;
}

// ---- 802.15.4 ----
struct Mesh { uint16_t pan=0xFFFF, source=0xFFFF; bool thread=false; };
// f starts at the frame control field. Thread secures frames at the MAC layer
// and Zigbee does not, which tells the two apart for data frames.
inline bool mesh(const uint8_t *f,int n,Mesh &m) {
    if (n<5) return false;
    int fcf=le16(f), type=fcf&7, dst=(fcf>>10)&3, src=(fcf>>14)&3;
    if (type==2 || type>3) return false;
    int at=3;
    uint16_t pan=0xFFFF;
    if (dst) { if (at+2>n) return false; pan=le16(f+at); at+=2+(dst==3?8:2); }
    if (src) {
        if (!(fcf&0x40)) { if (at+2>n) return false; pan=le16(f+at); at+=2; }
        if (src==2 && at+2<=n) m.source=le16(f+at);
    }
    if (pan==0xFFFF) return false;
    m.pan=pan; m.thread=(fcf&8)!=0;
    return true;
}

// ---- GPS (NMEA 0183) ----
struct Satellite { uint8_t id, elevation, snr; uint16_t azimuth; };
struct Fix {
    bool valid=false;
    double lat=0,lon=0;
    float alt=0,speed=0,course=0,hdop=99;   // metres, km/h, degrees
    int used=0, inView=0;
    char time[24]="";                       // UTC, YYYY-MM-DD HH:MM:SS
    Satellite sky[24]{};
    int skyCount=0;
    uint32_t heardAt=0, fixAt=0, skyAt=0;
};
inline double toDegrees(const char *v,const char *side) {
    double raw=atof(v);
    int whole=int(raw/100);
    double d=whole+(raw-whole*100)/60;
    return *side=='S' || *side=='W' ? -d : d;
}
// Takes one line; true when it was a sentence with a good checksum.
inline bool nmea(Fix &g,const char *line,uint32_t now) {
    if (line[0]!='$') return false;
    const char *star=strrchr(line,'*');
    if (!star || star-line>90 || strlen(star)<3) return false;
    uint8_t sum=0;
    for (const char *p=line+1;p<star;++p) sum^=uint8_t(*p);
    if (strtoul(star+1,nullptr,16)!=sum) return false;
    char text[92];
    int n=star-line-1;
    memcpy(text,line+1,n); text[n]=0;
    const char *part[24]; int parts=0;
    part[parts++]=text;
    for (char *p=text;*p && parts<24;++p) if (*p==',') { *p=0; part[parts++]=p+1; }
    if (strlen(part[0])<5) return true;
    g.heardAt=now;
    const char *kind=part[0]+strlen(part[0])-3;
    if (!strcmp(kind,"RMC") && parts>=10) {
        g.valid=part[2][0]=='A';
        if (g.valid) {
            g.lat=toDegrees(part[3],part[4]); g.lon=toDegrees(part[5],part[6]);
            g.speed=atof(part[7])*1.852f; g.course=atof(part[8]); g.fixAt=now;
        }
        const char *t=part[1],*d=part[9];
        if (strlen(t)>=6 && strlen(d)==6)
            snprintf(g.time,sizeof(g.time),"20%.2s-%.2s-%.2s %.2s:%.2s:%.2s",d+4,d+2,d,t,t+2,t+4);
    } else if (!strcmp(kind,"GGA") && parts>=10) {
        g.used=atoi(part[7]);
        if (part[8][0]) g.hdop=atof(part[8]);
        if (part[9][0]) g.alt=atof(part[9]);
    } else if (!strcmp(kind,"GSV") && parts>=4) {
        // Constellations report in turn. Start over once every few seconds.
        if (now-g.skyAt>4000) { g.skyCount=0; g.skyAt=now; }
        for (int i=4;i+3<parts;i+=4) {
            if (!part[i][0]) continue;
            Satellite s{uint8_t(atoi(part[i])),uint8_t(atoi(part[i+1])),uint8_t(atoi(part[i+3])),uint16_t(atoi(part[i+2])%360)};
            // The same number means different satellites in GPS, GLONASS and BeiDou.
            int k=0;
            while (k<g.skyCount && (g.sky[k].id!=s.id || g.sky[k].azimuth!=s.azimuth)) ++k;
            if (k<24) { g.sky[k]=s; if (k==g.skyCount) ++g.skyCount; }
        }
        g.inView=g.skyCount;
    }
    return true;
}
inline bool current(const Fix &g,uint32_t now) { return g.valid && now-g.fixAt<5000; }

// Great-circle distance in metres and initial bearing in degrees.
inline double distance(double lat1,double lon1,double lat2,double lon2) {
    constexpr double r=.017453292519943295;
    double a=sin((lat2-lat1)*r/2),b=sin((lon2-lon1)*r/2);
    double h=a*a+cos(lat1*r)*cos(lat2*r)*b*b;
    return 12742000*asin(sqrt(h<1?h:1));
}
inline double bearing(double lat1,double lon1,double lat2,double lon2) {
    constexpr double r=.017453292519943295;
    double y=sin((lon2-lon1)*r)*cos(lat2*r);
    double x=cos(lat1*r)*sin(lat2*r)-sin(lat1*r)*cos(lat2*r)*cos((lon2-lon1)*r);
    double d=atan2(y,x)/r;
    return d<0?d+360:d;
}
inline const char *compass(double degrees) {
    static const char *names[]={"N","NE","E","SE","S","SW","W","NW"};
    return names[int(degrees/45+.5)&7];
}

// ---- network grading ----
// `auth` is the ESP-IDF wifi_auth_mode_t number.
struct Grade { char letter; const char *why; };
inline Grade grade(int auth,bool wps) {
    switch (auth) {
    case 0: return {'F',"Open: not encrypted"};
    case 1: return {'F',"WEP: broken in minutes"};
    case 2: case 16: return {'D',"WPA only: outdated"};
    case 4: return {'C',"Still accepts old WPA"};
    case 8: return {'C',"WAPI: rarely updated"};
    }
    if (wps && (auth==3 || auth==7)) return {'C',"WPS on: guessable PIN"};
    switch (auth) {
    case 3: return {'B',"WPA2, fairly safe"};
    case 7: return {'B',"WPA3, also takes WPA2"};
    case 5: return {'B',"WPA2 Enterprise"};
    case 15: return {'B',"WPA2/WPA3 Enterprise"};
    case 9: return {'B',"Encrypted, no password"};
    case 6: case 11: case 12: return {'A',"WPA3"};
    case 10: case 14: return {'A',"WPA3 Enterprise"};
    case 13: return {'A',"DPP: keyed per device"};
    }
    return {'C',"Security type unknown"};
}
// Two networks share a name, and one is open while the other wants a password:
// how a fake copy looks. Enhanced Open (9) legitimately has an open twin.
inline bool twins(int authA,int authB) { return (authA==0)!=(authB==0) && authA!=9 && authB!=9; }

// Weak signal far out, strong near the middle: 0 (here) to 1 (edge).
inline float range(int rssi) { return std::clamp((-38-rssi)/60.f,0.f,1.f); }

// ---- analog video channels ----
// The names pilots use for a frequency: the ones within 6 MHz, nearest first, at
// most three. False if there is none.
inline bool videoNames(int mhz,char *out,size_t size) {
    struct Band { char letter; uint16_t mhz[8]; };
    static constexpr Band bands[]={
        {'R',{5658,5695,5732,5769,5806,5843,5880,5917}}, {'F',{5740,5760,5780,5800,5820,5840,5860,5880}},
        {'A',{5865,5845,5825,5805,5785,5765,5745,5725}}, {'B',{5733,5752,5771,5790,5809,5828,5847,5866}},
        {'E',{5705,5685,5665,5645,5885,5905,5925,5945}}, {'L',{5362,5399,5436,5473,5510,5547,5584,5621}}};
    out[0]=0; int used=0;
    for (int off=0,given=0;off<=6 && given<3;++off) for (auto &b:bands) for (int k=0;k<8 && given<3;++k)
        if (abs(b.mhz[k]-mhz)==off) used+=snprintf(out+used,size-used,"%s%c%d",given++?" ":"",b.letter,k+1);
    return out[0];
}

// ---- many names, one transmitter ----
// Radio gear that pretends to be many devices sends them all from one place with
// one power, so they arrive equally strong. Real ones are spread out.
// Finds the most values that lie within `width` dB; low is the weakest of them.
inline int together(int8_t *rssi,int n,int width,int &low) {
    std::sort(rssi,rssi+n);
    int most=0; low=0;
    for (int a=0,b=0;b<n;++b) {
        while (rssi[b]-rssi[a]>width) ++a;
        if (b-a+1>most) { most=b-a+1; low=rssi[a]; }
    }
    return most;
}
// Stronger than a 20 dBm transmitter can arrive from so far away: free space and
// 12 dB on top, for good antennas and errors. Nothing is said below 300 m.
inline bool tooStrong(double metres,int rssi) { return metres>=300 && rssi>-5-20*std::log10(metres); }
// Marks drones that look made up: four or more equally strong ones, or one that
// is too strong for where it says it is. Two that claim to be far apart cannot
// both be close by. Returns how many; one: how many share a strength.
constexpr int SwarmWidth=5, SwarmLeast=4;
inline int spoofs(Drone *list,int n,const Fix *here,int &one) {
    int8_t rssi[32]; int low=0;
    n=std::min(n,32);
    for (int i=0;i<n;++i) rssi[i]=list[i].rssi;
    one=together(rssi,n,SwarmWidth,low);
    if (one<SwarmLeast) one=0;
    int marked=0;
    for (int i=0;i<n;++i) {
        auto &d=list[i];
        d.spoof=one && d.rssi>=low && d.rssi<=low+SwarmWidth;
        if (d.located && here && tooStrong(distance(here->lat,here->lon,d.lat,d.lon),d.rssi)) d.spoof=true;
        if (d.located) for (int k=0;k<n && !d.spoof;++k) if (k!=i && list[k].located) {
            const double half=distance(list[k].lat,list[k].lon,d.lat,d.lon)/2;
            d.spoof=tooStrong(half,d.rssi) && tooStrong(half,list[k].rssi);
        }
        marked+=d.spoof;
    }
    return marked;
}

// ---- Bluetooth popup spam ----
// What an advert makes phones and computers nearby ask about.
enum class Popup : uint8_t { None, Apple, Android, Windows, Samsung, Tag };
constexpr int Popups=6;
inline Popup popup(const uint8_t *p,int size) {
    int n;
    TrackerInfo tag;
    if (tracker(p,size,tag)) return Popup::Tag;
    if (auto d=field(p,size,0xFF,0x004C,n)) return n>=2 && (d[0]==0x07 || d[0]==0x0F)?Popup::Apple:Popup::None;
    if (field(p,size,0x16,0xFE2C,n)) return n==3?Popup::Android:Popup::None;       // a model that offers to pair
    if (auto d=field(p,size,0xFF,0x0006,n)) return n>=1 && d[0]==0x03?Popup::Windows:Popup::None;
    if (auto d=field(p,size,0xFF,0x0075,n))
        return n>=4 && ((d[0]==0x42 && d[1]==0x09) || (d[0]==0x01 && !d[1] && d[2]==0x02))?Popup::Samsung:Popup::None;
    return Popup::None;
}
// Everyone heard in the last minute. An address that first shows up once the
// listening has settled is new. Spam uses a new address for every few adverts.
struct Crowd {
    static constexpr int Max=160, Width=10, Floor=-84;       // below Floor every strength looks alike
    static constexpr uint32_t Settle=6000, Window=10000, Keep=60000;
    struct One { uint32_t key,first,last; int8_t rssi; Popup kind; bool fresh; } list[Max];
    int count=0;
    uint32_t began=0;
    // Set by judge(), over the last ten seconds:
    int fresh=0, strong=0, same=0, low=0, mid=0;             // new ones; loud enough to judge; equally strong, mid: how strong
    int kinds[Popups]={};                                    // popups among the equally strong
    int level=0;                                             // 1 possible, 2 likely
    void start(uint32_t now) { count=fresh=strong=same=low=level=0; began=now; }
    bool settled(uint32_t now) const { return now-began>=Settle; }
    void hear(uint32_t key,int rssi,Popup kind,uint32_t now) {
        int i=0;
        while (i<count && list[i].key!=key) ++i;
        if (i==count) {
            if (count==Max) { for (int k=i=0;k<Max;++k) if (int32_t(list[k].last-list[i].last)<0) i=k; }
            else ++count;
            list[i]={key,now,now,int8_t(rssi),kind,settled(now)};
        }
        auto &o=list[i];
        o.last=now; o.rssi=int8_t((o.rssi*3+rssi)/4);
        if (kind!=Popup::None) o.kind=kind;
    }
    static bool counts(const One &o,uint32_t now) { return o.fresh && now-o.first<Window; }
    void judge(uint32_t now) {
        for (int i=0;i<count;) if (now-list[i].last>Keep) list[i]=list[--count]; else ++i;
        int8_t rssi[Max];
        fresh=strong=0;
        for (int i=0;i<count;++i) if (counts(list[i],now)) { ++fresh; if (list[i].rssi>=Floor) rssi[strong++]=list[i].rssi; }
        same=together(rssi,strong,Width,low);
        std::fill(kinds,kinds+Popups,0);
        int sum=0;
        for (int i=0;i<count;++i) if (inside(list[i],now)) { ++kinds[int(list[i].kind)]; sum+=list[i].rssi; }
        mid=same?sum/same:0;
        const int asks=same-kinds[0];
        // In a street new devices come at every strength, and few ask for anything.
        const bool one=same*3>=strong*2;
        level=!one?0:(same>=12 && asks*2>=same) || same>=25?2:(same>=9 && asks*2>=same) || same>=18?1:0;
    }
    bool inside(const One &o,uint32_t now) const { return counts(o,now) && o.rssi>=std::max(low,Floor) && o.rssi<=low+Width; }
};
}
