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
// ---- the WigleWifi 1.6 format, so a session can be uploaded to wigle.net ----
constexpr char WigleColumns[]="MAC,SSID,AuthMode,FirstSeen,Channel,Frequency,RSSI,CurrentLatitude,CurrentLongitude,AltitudeMeters,AccuracyMeters,RCOIs,MfgrId,Type";
inline std::string wigleHeader(const char *version,const char *board) {
    return std::string("WigleWifi-1.6,appRelease=")+version+",model="+board+",release="+version+",device=HEXDECK,display=,board="+board+",brand=HEXDECK,star=Sol,body=3,subBody=0";
}
// Names as they are on the air, except for what would break a line into other columns.
inline std::string wigleName(const char *name) {
    if (!strcmp(name,"[Hidden]") || !strcmp(name,"[Unnamed]")) return "";
    std::string out;
    for (const char *p=name;*p;++p) out+=*p==',' || *p=='"' || uint8_t(*p)<32?'_':*p;
    return out;
}
// Networks whose owner does not want them mapped.
inline bool wigleSkips(const char *name) { const size_t n=strlen(name); return n>=6 && !strcmp(name+n-6,"_nomap"); }
inline int wigleMHz(int channel) { return channel==14?2484:channel>=1 && channel<=13?2407+5*channel:channel>=32 && channel<=177?5000+5*channel:0; }
// Where and when one round was heard.
struct Spot { char time[24]; double lat,lon; float altitude,accuracy; };
inline std::string wiglePlace(const Spot &s) {
    char b[80]; snprintf(b,sizeof(b),"%.6f,%.6f,%.1f,%.1f",s.lat,s.lon,s.altitude,s.accuracy); return b;
}
inline std::string wigleWifi(const Spot &s,const char *mac,const char *name,const std::string &lock,int channel,int rssi) {
    return std::string(mac)+","+wigleName(name)+","+lock+"[ESS],"+s.time+","+std::to_string(channel)+","+std::to_string(wigleMHz(channel))+","+
           std::to_string(rssi)+","+wiglePlace(s)+",,,WIFI";
}
// The company number in a Bluetooth advert, or -1.
inline int wigleMaker(const uint8_t *p,int size) {
    for (int at=0;at+1<size && p[at] && at+1+p[at]<=size;at+=1+p[at]) if (p[at+1]==0xFF && p[at]>=3) return p[at+2]|p[at+3]<<8;
    return -1;
}
// How a network is locked, from Espressif's number for it.
inline std::string wigleLock(int auth,bool wps) {
    static const char *const locks[]={"","[WEP]","[WPA-PSK]","[WPA2-PSK]","[WPA-PSK][WPA2-PSK]","[WPA2-EAP]","[WPA3-SAE]","[WPA2-PSK][WPA3-SAE]",
        "[WAPI-PSK]","[OWE]","[WPA3-EAP]","[WPA3-SAE]","[WPA2-PSK][WPA3-SAE]","[DPP]","[WPA3-EAP]","[WPA2-EAP][WPA3-EAP]","[WPA-EAP]"};
    return std::string(auth>=0 && auth<17?locks[auth]:"")+(wps?"[WPS]":"");
}
// maker: the company number in the advert, or -1.
inline std::string wigleBle(const Spot &s,const char *mac,const char *name,int rssi,int maker) {
    return std::string(mac)+","+wigleName(name)+",Misc [LE],"+s.time+",0,,"+std::to_string(rssi)+","+wiglePlace(s)+",,"+(maker<0?"":std::to_string(maker))+",BLE";
}
// Addresses that change every few minutes would only fill a map with phones.
inline bool passing(const char *mac,bool random) { return random && strchr("01234567",mac[0]); }
inline uint32_t digest(uint32_t h,const uint8_t *p,size_t n) {
    for (size_t i=0;i<n;++i) h=(h^p[i])*16777619u;
    return h;
}
}
