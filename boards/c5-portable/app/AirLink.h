#pragma once
// Replaces the firmware's AirLink.h. The portable C5 holds the links to the
// scanners and the pairing; this side shows them and passes the lines through.
#include "Radio.h"
#include "DualBand.h"
namespace airlink {
namespace air=dualband::air;
constexpr int WhoSize=6+1+12, SlotSize=9+WhoSize;
struct Known { bool paired=false; air::Scanner who{}; };
inline Known remote[air::Slots];         // the C5's pairing, as it last said
inline bool synced=false, looking=false;
inline uint32_t toldAt=0;
inline bool same(const Known &k,const air::Slot &s) { return k.paired==s.paired && (!k.paired || !memcmp(&k.who,&s.who,sizeof(k.who))); }
inline void readWho(const uint8_t *p,air::Scanner &w) { w={}; memcpy(w.mac,p,6); w.type=p[6]; memcpy(w.name,p+7,12); w.name[11]=0; }
inline void send(int slot,const char *line) {
    std::vector<uint8_t> f{'l',uint8_t(slot)};
    f.insert(f.end(),line,line+strlen(line));
    port::send(f.data(),f.size());
}
inline void begin() { air::send=send; }
inline void pause() {}
inline void status(const uint8_t *p,size_t n) {          // an S frame
    if (n<1+air::Slots*SlotSize) return;
    ++p; --n;
    for (int i=0;i<air::Slots;++i,p+=SlotSize,n-=SlotSize) {
        auto &s=air::slots[i];
        const bool mine=synced && !same(remote[i],s);    // changed here, and the C5 does not know yet
        remote[i].paired=p[0]; readWho(p+9,remote[i].who);
        if (!mine) { s.paired=remote[i].paired; s.who=remote[i].who; }
        const auto was=s.link.load();
        s.link=s.paired?air::Link(p[1]):air::Link::Off;
        s.where=char(p[2]); s.code=p[3]|p[4]<<8; s.tries=p[5]; s.lasted=p[6]|p[7]<<8; s.rssi=int8_t(p[8]);
        if (was==air::Link::Up && s.link!=air::Link::Up) { s.line.length=0; dualband::lost(dualband::airPort(i)); }
    }
    synced=true;
    for (;n>=WhoSize+1;p+=WhoSize+1,n-=WhoSize+1) {
        air::Seen s{}; readWho(p,s.who); s.rssi=int8_t(p[WhoSize]); s.at=millis();
        air::heard.put(s);
    }
}
inline void words(const uint8_t *p,size_t n) { if (n>2 && p[1]<air::Slots) air::slots[p[1]].received(p+2,n-2); }     // an L frame
// The connection to the C5 is gone, or new.
inline void lost() {
    for (int i=0;i<air::Slots;++i) if (air::slots[i].link==air::Link::Up) { air::slots[i].link=air::Link::Trying; dualband::lost(dualband::airPort(i)); }
    looking=false;
}
inline void tick(uint32_t now,bool,const char *) {
    ble::tick();
    if (looking!=air::looking) { looking=air::looking; port::tell({'k',uint8_t(looking)}); }
    bool differs=false;
    for (int i=0;i<air::Slots;++i) differs|=!same(remote[i],air::slots[i]);
    if (!synced || !differs || now-toldAt<1000) return;
    toldAt=now;
    std::vector<uint8_t> f{'p'};
    for (auto &s:air::slots) {
        f.push_back(s.paired); f.insert(f.end(),s.who.mac,s.who.mac+6); f.push_back(s.who.type);
        f.insert(f.end(),s.who.name,s.who.name+12);
    }
    port::send(f.data(),f.size());
}
}
