#pragma once
// Wi-Fi surveys are done by the portable C5. It cannot join a network: it runs its own.
#include "Arduino.h"
enum wifi_auth_mode_t { WIFI_AUTH_OPEN,WIFI_AUTH_WEP,WIFI_AUTH_WPA_PSK,WIFI_AUTH_WPA2_PSK,WIFI_AUTH_WPA_WPA2_PSK,WIFI_AUTH_ENTERPRISE,WIFI_AUTH_WPA3_PSK,
    WIFI_AUTH_WPA2_WPA3_PSK,WIFI_AUTH_WAPI_PSK,WIFI_AUTH_OWE,WIFI_AUTH_WPA3_ENT_192,WIFI_AUTH_WPA3_EXT_PSK,WIFI_AUTH_WPA3_EXT_PSK_MIXED_MODE,WIFI_AUTH_DPP,
    WIFI_AUTH_WPA3_ENTERPRISE,WIFI_AUTH_WPA2_WPA3_ENTERPRISE,WIFI_AUTH_WPA_ENTERPRISE };
constexpr int WIFI_SCAN_RUNNING=-1, WIFI_SCAN_FAILED=-2, WL_CONNECTED=3;
struct wifi_ap_record_t { uint8_t bssid[6]; char ssid[33]; uint8_t channel; int8_t rssi; uint8_t auth; bool wps; };
struct Address { uint32_t v=0; operator uint32_t() const { return v; } String toString() const { return "0.0.0.0"; } };
inline uint32_t ntohl(uint32_t v) { return __builtin_bswap32(v); }
enum arduino_event_id_t { ARDUINO_EVENT_WIFI_STA_CONNECTED, ARDUINO_EVENT_WIFI_STA_DISCONNECTED };
struct arduino_event_info_t { struct { uint8_t reason; } wifi_sta_disconnected; };
constexpr int WIFI_FAST_SCAN=0, WIFI_ALL_CHANNEL_SCAN=1;
struct RemoteWifi {
    std::vector<wifi_ap_record_t> list;
    int state=WIFI_SCAN_FAILED;
    uint32_t newsAt=0;
    int scanNetworks(bool,bool,bool,int ms,int channel=0,const char* =nullptr,const uint8_t *only=nullptr) {
        uint8_t f[11]={'w',uint8_t(channel),uint8_t(ms),uint8_t(ms>>8),only!=nullptr};
        if (only) memcpy(f+5,only,6);
        list.clear(); state=WIFI_SCAN_RUNNING; newsAt=millis();
        port::send(f,sizeof(f));
        return state;
    }
    int scanComplete() {
        if (state==WIFI_SCAN_RUNNING && millis()-newsAt>30000) state=WIFI_SCAN_FAILED;
        return state;
    }
    void heard(const uint8_t *p,size_t n) {             // a W or w frame
        if (state!=WIFI_SCAN_RUNNING || n<2) return;
        newsAt=millis();
        for (size_t i=2;i+11<=n && i+11+p[i+10]<=n;i+=11+p[i+10]) {
            wifi_ap_record_t r{};
            memcpy(r.bssid,p+i,6); r.channel=p[i+6]; r.rssi=int8_t(p[i+7]); r.auth=p[i+8]; r.wps=p[i+9];
            memcpy(r.ssid,p+i+11,std::min<size_t>(p[i+10],32));
            if (list.size()<200) list.push_back(r);
        }
        if (p[0]=='W') state=p[1]?WIFI_SCAN_FAILED:int(list.size());
    }
    void lost() { if (state==WIFI_SCAN_RUNNING) state=WIFI_SCAN_FAILED; }
    bool has(int i) const { return i>=0 && i<int(list.size()); }
    void scanDelete() { list.clear(); if (state>=0) state=WIFI_SCAN_FAILED; }
    int status() { return 0; }
    String SSID() { return ""; }
    String SSID(int i) { return has(i)?list[i].ssid:""; }
    String BSSIDstr(int i) { char s[18]=""; if (has(i)) { auto b=list[i].bssid; snprintf(s,18,"%02X:%02X:%02X:%02X:%02X:%02X",b[0],b[1],b[2],b[3],b[4],b[5]); } return s; }
    uint8_t *BSSID(int i=0) { static uint8_t none[6]; return has(i)?list[i].bssid:none; }
    int RSSI(int i=0) { return has(i)?list[i].rssi:-100; }
    int channel(int i=0) { return has(i)?list[i].channel:0; }
    wifi_auth_mode_t encryptionType(int i) { return has(i)?wifi_auth_mode_t(list[i].auth):WIFI_AUTH_OPEN; }
    void *getScanInfoByIndex(int i) { return has(i)?&list[i]:nullptr; }
    Address localIP() { return {}; } Address gatewayIP() { return {}; } Address subnetMask() { return {}; } Address dnsIP() { return {}; }
    void disconnect(bool,bool) {}
    struct { bool begin() { return true; } bool connect(const char*,const char*) { return false; } } STA;
    void onEvent(void (*)(arduino_event_id_t,arduino_event_info_t)) {}
    void setScanMethod(int) {} bool reconnect() { return false; }
    void setMinSecurity(int) {} void persistent(bool) {} void setAutoReconnect(bool) {} void setScanTimeout(int) {}
};
inline RemoteWifi WiFi;
inline void esp_wifi_scan_stop() { if (WiFi.state==WIFI_SCAN_RUNNING) { port::tell({'x'}); WiFi.state=WIFI_SCAN_FAILED; } }
