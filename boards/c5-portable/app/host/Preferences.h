#pragma once
// Settings live in the browser. The pairing is the C5's own, see AirLink.h.
#include "Arduino.h"
struct Preferences {
    static std::string hex(const uint8_t *p,size_t n) { std::string s; char b[3]; while (n--) { snprintf(b,3,"%02x",*p++); s+=b; } return s; }
    bool begin(const char*,bool) { return true; }
    size_t getBytes(const char *k,void *p,size_t n) {
        const std::string s=port::stored(k);
        if (s.size()/2>n) return 0;
        for (size_t i=0;i<s.size()/2;++i) static_cast<uint8_t*>(p)[i]=uint8_t(strtoul(s.substr(2*i,2).c_str(),nullptr,16));
        return s.size()/2;
    }
    size_t putBytes(const char *k,const void *p,size_t n) { port::store(k,hex(static_cast<const uint8_t*>(p),n)); return n; }
    void remove(const char *k) { port::store(k,""); }
    uint8_t getUChar(const char *k,int d) { uint8_t v; return getBytes(k,&v,1)==1?v:uint8_t(d); }
    bool getBool(const char *k,bool d) { return getUChar(k,d); }
    size_t putUChar(const char *k,int v) { uint8_t b=uint8_t(v); return putBytes(k,&b,1); }
    size_t putBool(const char *k,bool v) { return putUChar(k,v); }
};
