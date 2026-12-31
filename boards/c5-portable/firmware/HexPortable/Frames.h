#pragma once
// The frames that go to and come from the browser, listed in app/host/Port.h.
#include <cstdint>
#include <cstring>
#include <vector>
#include "DualBand.h"
namespace frames {
namespace air=dualband::air;
using Bytes=std::vector<uint8_t>;
constexpr int WhoSize=6+1+12, PairSize=1+WhoSize;
inline void who(Bytes &f,const air::Scanner &w) { f.insert(f.end(),w.mac,w.mac+6); f.push_back(w.type); f.insert(f.end(),w.name,w.name+12); }
inline Bytes status() {
    Bytes f{'S'};
    for (auto &s:air::slots) {
        f.insert(f.end(),{uint8_t(s.paired),uint8_t(s.link.load()),uint8_t(s.where),uint8_t(s.code),uint8_t(s.code>>8),
                          uint8_t(s.tries),uint8_t(s.lasted),uint8_t(s.lasted>>8),uint8_t(s.rssi)});
        who(f,s.who);
    }
    if (air::looking) for (int i=0;i<air::count;++i) { who(f,air::near[i].who); f.push_back(uint8_t(air::near[i].rssi)); }
    return f;
}
// True if the pairing changed. A scanner is taken once only.
inline bool pair(const uint8_t *p,size_t n) {
    if (n!=1+air::Slots*PairSize) return false;
    air::Slot *slots=air::slots;
    bool changed=false;
    ++p;
    for (int i=0;i<air::Slots;++i,p+=PairSize) {
        air::Scanner w{};
        bool on=p[0]==1;
        if (on) { memcpy(w.mac,p+1,6); w.type=p[7]&3; memcpy(w.name,p+8,11); }
        for (char &c:w.name) if (c && (c<32 || c>126)) c='?';
        for (int k=0;k<i;++k) on&=!(slots[k].paired && !memcmp(slots[k].who.mac,w.mac,6));
        if (!on) w={};
        if (on==slots[i].paired && !memcmp(&w,&slots[i].who,sizeof(w))) continue;
        slots[i].paired=on; slots[i].who=w; changed=true;
    }
    return changed;
}
inline void network(Bytes &f,const uint8_t *bssid,int channel,int rssi,int auth,bool wps,const char *name) {
    const int n=strnlen(name,32);
    f.insert(f.end(),bssid,bssid+6);
    f.insert(f.end(),{uint8_t(channel),uint8_t(rssi),uint8_t(auth),uint8_t(wps),uint8_t(n)});
    f.insert(f.end(),name,name+n);
}
template<class Advert> void advert(Bytes &f,const Advert &a) {
    f.insert(f.end(),a.mac,a.mac+6);
    f.insert(f.end(),{a.flags,uint8_t(a.rssi),a.length});
    f.insert(f.end(),a.payload,a.payload+a.length);
}
// A password for the network: 8 to 63 plain characters.
inline bool password(const char *p) {
    size_t n=strlen(p);
    if (n<8 || n>63) return false;
    for (;*p;++p) if (*p<32 || *p>126) return false;
    return true;
}
}
