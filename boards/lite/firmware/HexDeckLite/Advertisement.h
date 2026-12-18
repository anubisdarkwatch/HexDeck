#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace adv {
inline std::string hex(const uint8_t *p, size_t n, bool reverse=false) {
    static const char digits[]="0123456789ABCDEF";
    std::string out;
    for (size_t i=0;i<n;++i) {
        uint8_t v=p[reverse ? n-1-i : i];
        out+=digits[v>>4]; out+=digits[v&15];
    }
    return out;
}
inline std::string uuid(const uint8_t *p, size_t n) {
    std::string s=hex(p,n,true);
    if (n==16) {
        for (size_t pos : {8,13,18,23}) s.insert(pos,"-");
    }
    return s;
}
inline std::string printable(const uint8_t *p, size_t n) {
    std::string s;
    for (size_t i=0;i<n;++i) s+=p[i]>=32 && p[i]<127 ? char(p[i]) : '?';
    return s;
}
struct Fields {
    std::string name;
    std::vector<std::string> lines;
};
inline Fields decode(const uint8_t *p,size_t size) {
    Fields out;
    size_t offset=0;
    while (offset<size) {
        unsigned length=p[offset++];
        if (!length) break;
        if (length>size-offset) { out.lines.emplace_back("Incomplete advertising field"); break; }
        uint8_t type=p[offset];
        const uint8_t *v=p+offset+1;
        size_t n=length-1;
        offset+=length;
        if (type==8 || type==9) {
            if (type==9 || out.name.empty()) out.name=printable(v,n);
        } else if (type>=2 && type<=7) {
            size_t width=type<=3 ? 2 : type<=5 ? 4 : 16;
            for (size_t i=0;i+width<=n;i+=width)
                out.lines.push_back("Service UUID  "+uuid(v+i,width));
            if (n%width) out.lines.emplace_back("Incomplete service UUID");
        } else if (type==0x16 || type==0x20 || type==0x21) {
            size_t width=type==0x16 ? 2 : type==0x20 ? 4 : 16;
            if (n>=width) {
                out.lines.push_back("Service data  "+uuid(v,width));
                if (n>width) out.lines.push_back("Data  "+hex(v+width,n-width));
            } else out.lines.emplace_back("Incomplete service data");
        } else if (type==0xff && n>=2) {
            out.lines.push_back("Company ID  0x"+hex(v,2,true));
            if (n>2) out.lines.push_back("Mfr data  "+hex(v+2,n-2));
        } else if (type==0x0a && n==1) {
            out.lines.push_back("TX power  "+std::to_string(static_cast<int8_t>(*v))+" dBm");
        } else if (type==1 && n==1) out.lines.push_back("Flags  0x"+hex(v,1));
        else if (type==0x19 && n==2) out.lines.push_back("Appearance  0x"+hex(v,2,true));
        else out.lines.push_back("AD "+hex(&type,1)+"  "+hex(v,n));
    }
    return out;
}
}
