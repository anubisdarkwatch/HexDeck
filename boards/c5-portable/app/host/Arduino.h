// A stand-in for the Arduino core, so that the firmware's own main.cpp runs in a browser.
#pragma once
#include <cassert>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <functional>
#include <initializer_list>
#include <map>
#include <string>
#include <vector>
#include "Port.h"
inline uint32_t millis() { return uint32_t(port::now()); }
inline void delay(uint32_t ms) { port::rest(int(ms)); }
inline uint32_t esp_random() { return uint32_t(rand())^uint32_t(rand())<<16; }
class String {
public:
    std::string s;
    String(const char *t="") : s(t) {}
    String(int n) : s(std::to_string(n)) {}
    const char *c_str() const { return s.c_str(); }
    unsigned length() const { return s.size(); }
    String operator+(const String &o) const { String r; r.s=s+o.s; return r; }
    void toCharArray(char *to,size_t n) const { snprintf(to,n,"%s",s.c_str()); }
};
struct { void begin(int) {} void printf(const char *,...) {} } inline Serial;
struct { void restart() {} } inline ESP;
