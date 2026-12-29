#pragma once
#include "Arduino.h"
struct Preferences {
    std::map<std::string,std::string> &kept=fake::kept;
    bool begin(const char*,bool) { return true; }
    int num(const char *k,int d) { return kept.count(k)?atoi(kept[k].c_str()):d; }
    uint8_t getUChar(const char *k,int d) { return num(k,d); }
    bool getBool(const char *k,bool d) { return num(k,d); }
    size_t putUChar(const char *k,int v) { kept[k]=std::to_string(v); return 1; }
    size_t putBool(const char *k,bool v) { return putUChar(k,v); }
    void remove(const char *k) { kept.erase(k); }
    size_t putBytes(const char *k,const void *p,size_t n) { kept[k].assign(static_cast<const char*>(p),n); return n; }
    size_t getBytes(const char *k,void *p,size_t n) { auto &v=kept[k]; if (v.size()>n) return 0; memcpy(p,v.data(),v.size()); return v.size(); }
};
