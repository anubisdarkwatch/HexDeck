#pragma once
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace field {
struct Key {
    char address[18];
    char kind; // W: Wi-Fi BSSID, P/R: public/random BLE address
    bool operator==(const Key &rhs) const {
        return kind==rhs.kind && strcmp(address,rhs.address)==0;
    }
};
inline bool contains(const std::vector<Key> &keys,const Key &id) {
    return std::find(keys.begin(),keys.end(),id)!=keys.end();
}
inline const char *change(bool baseline,bool seen) {
    return baseline ? "baseline" : seen ? "seen_again" : "new";
}
inline std::string quotedName(const char *name) {
    std::string out="\"";
    // Quoting alone does not prevent spreadsheets evaluating broadcast names.
    const char *first=name;
    while (*first==' ') ++first;
    if (*first && strchr("=+-@",*first)) out+='\'';
    for (const char *p=name;*p;++p) {
        if (*p=='"') out+='"';
        out+=*p;
    }
    return out+'"';
}
inline uint32_t digest(uint32_t h,const uint8_t *p,size_t n) {
    for (size_t i=0;i<n;++i) h=(h^p[i])*16777619u;
    return h;
}
}
