#pragma once
// Rules behind Home Guard and Fake AP. No hardware calls, so tests/ward.cpp can
// check every case.
#include "Arsenal.h"

namespace ward {
// ---- the home network ----
constexpr int Radios=8, Devices=64;
struct Trusted { uint8_t mac[6], auth, wps; };
struct Home { uint8_t version=1, count=0; char name[33]=""; Trusted radio[Radios]{}; };    // saved as is
struct Known { uint8_t version=1, count=0, mac[Devices][6]{}; };                           // saved as is
enum class Sight : uint8_t { Other, Fine, Wps, Weaker, Stranger };

inline int find(const Home &h,const uint8_t *mac) {
    for (int i=0;i<h.count;++i) if (!memcmp(h.radio[i].mac,mac,6)) return i;
    return -1;
}
// Compares one network from a survey with what was saved.
inline Sight judge(const Home &h,const char *name,const uint8_t *mac,int auth,bool wps) {
    if (!h.name[0] || strcmp(h.name,name)) return Sight::Other;
    int i=find(h,mac);
    if (i<0) return Sight::Stranger;
    if (arsenal::grade(auth,false).letter>arsenal::grade(h.radio[i].auth,false).letter) return Sight::Weaker;
    return wps && !h.radio[i].wps ? Sight::Wps : Sight::Fine;
}
// Adds a radio, or takes over its new settings. The oldest makes room.
inline void trust(Home &h,const uint8_t *mac,int auth,bool wps) {
    int i=find(h,mac);
    if (i<0) {
        if (h.count==Radios) memmove(h.radio,h.radio+1,--h.count*sizeof(Trusted));
        i=h.count++;
    }
    memcpy(h.radio[i].mac,mac,6); h.radio[i].auth=auth; h.radio[i].wps=wps;
}

// ---- the devices on it ----
inline bool knows(const Known &k,const uint8_t *mac) {
    for (int i=0;i<k.count;++i) if (!memcmp(k.mac[i],mac,6)) return true;
    return false;
}
inline void learn(Known &k,const uint8_t *mac) {
    if (knows(k,mac)) return;
    if (k.count==Devices) memmove(k.mac,k.mac+1,--k.count*6);
    memcpy(k.mac[k.count++],mac,6);
}

// ---- one radio, many names ----
// An honest access point uses one address per name. A fake one says yes to
// whatever phones ask for, so its address turns up with name after name.
constexpr int Many=3, Slots=8;
constexpr uint32_t Window=60000, Quiet=90000, Remember=600000;
struct Radio {
    uint8_t mac[6], channel;
    int8_t rssi;
    uint8_t most;                    // names within one minute, the highest count so far
    uint32_t last, key[Slots], at[Slots];
    char name[Many][21];             // the text of the first slots
    bool caught() const { return most>=Many; }
};
struct Roster {
    static constexpr int Max=32;
    Radio list[Max];
    int count=0;
    int names(const Radio &r,uint32_t now) const {
        int n=0;
        for (int i=0;i<Slots;++i) n+=r.key[i] && now-r.at[i]<Window;
        return n;
    }
    // True when this name is the one that gives the radio away.
    bool hear(const uint8_t *mac,const char *name,int channel,int rssi,uint32_t now) {
        int i=0;
        while (i<count && memcmp(list[i].mac,mac,6)) ++i;
        if (i==count) {
            if (count==Max) {
                // Make room: the longest silent radio that is not under suspicion.
                i=-1;
                for (int k=0;k<Max;++k)
                    if (!list[k].caught() && (i<0 || int32_t(list[k].last-list[i].last)<0)) i=k;
                if (i<0) return false;
            } else ++count;
            list[i]={};
            memcpy(list[i].mac,mac,6);
            list[i].rssi=rssi;
        }
        Radio &r=list[i];
        r.channel=channel; r.rssi=(r.rssi*3+rssi)/4; r.last=now;
        uint32_t key=arsenal::hash(reinterpret_cast<const uint8_t*>(name),strlen(name))|1;
        int slot=0;
        while (slot<Slots && r.key[slot]!=key) ++slot;
        if (slot==Slots) {
            // An empty slot, or the name heard longest ago.
            slot=0;
            for (int k=0;k<Slots;++k) {
                if (!r.key[k]) { slot=k; break; }
                if (int32_t(r.at[k]-r.at[slot])<0) slot=k;
            }
            r.key[slot]=key;
            if (slot<Many) snprintf(r.name[slot],sizeof(r.name[slot]),"%.20s",name);
        }
        r.at[slot]=now;
        bool before=r.caught();
        r.most=std::max<int>(r.most,names(r,now));
        return r.caught() && !before;
    }
    void tidy(uint32_t now) {
        for (int i=0;i<count;)
            if (now-list[i].last>(list[i].caught()?Remember:Quiet)) list[i]=list[--count]; else ++i;
    }
};
}
