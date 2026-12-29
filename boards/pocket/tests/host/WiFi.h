#pragma once
#include "Arduino.h"
enum wifi_auth_mode_t { WIFI_AUTH_OPEN,WIFI_AUTH_WEP,WIFI_AUTH_WPA_PSK,WIFI_AUTH_WPA2_PSK,WIFI_AUTH_WPA_WPA2_PSK,WIFI_AUTH_ENTERPRISE,WIFI_AUTH_WPA3_PSK,
    WIFI_AUTH_WPA2_WPA3_PSK,WIFI_AUTH_WAPI_PSK,WIFI_AUTH_OWE,WIFI_AUTH_WPA3_ENT_192,WIFI_AUTH_WPA3_EXT_PSK,WIFI_AUTH_WPA3_EXT_PSK_MIXED_MODE,WIFI_AUTH_DPP,
    WIFI_AUTH_WPA3_ENTERPRISE,WIFI_AUTH_WPA2_WPA3_ENTERPRISE,WIFI_AUTH_WPA_ENTERPRISE };
constexpr int WIFI_SCAN_RUNNING=-1, WIFI_SCAN_FAILED=-2, WL_CONNECTED=3;
struct wifi_ap_record_t { bool wps; };
struct Address { uint32_t v=0; operator uint32_t() const { return v; } String toString() const { return "0.0.0.0"; } };
inline uint32_t ntohl(uint32_t v) { return __builtin_bswap32(v); }
enum arduino_event_id_t { ARDUINO_EVENT_WIFI_STA_CONNECTED, ARDUINO_EVENT_WIFI_STA_DISCONNECTED };
struct arduino_event_info_t { struct { uint8_t reason; } wifi_sta_disconnected; };
constexpr int WIFI_FAST_SCAN=0, WIFI_ALL_CHANNEL_SCAN=1;
// Nothing on the air: every scan ends after a second without a result.
struct FakeWifi {
    uint32_t began=0; int link=0; uint32_t ip=0;
    int scanNetworks(bool,bool,bool,int,int=0,const char* =nullptr,const uint8_t* =nullptr) { began=millis(); return WIFI_SCAN_RUNNING; }
    int scanComplete() { return millis()-began<1000?WIFI_SCAN_RUNNING:0; }
    void scanDelete() {}
    int status() { return link; }
    String SSID(int=0) { return ""; }
    String BSSIDstr(int) { return ""; }
    uint8_t *BSSID(int=0) { static uint8_t m[6]; return m; }
    int RSSI(int=0) { return -50; }
    int channel(int=0) { return 6; }
    wifi_auth_mode_t encryptionType(int) { return WIFI_AUTH_OPEN; }
    void *getScanInfoByIndex(int) { return nullptr; }
    Address localIP() { return {ip}; } Address gatewayIP() { return {}; } Address subnetMask() { return {}; } Address dnsIP() { return {}; }
    void disconnect(bool,bool) { link=0; }
    // refuse: the radio does not take logins. asks counts the ones handed over.
    struct { bool refuse=false; int asks=0; bool begin() { return true; }
             bool connect(const char*,const char*) { ++asks; return !refuse; } } STA;
    void (*told)(arduino_event_id_t,arduino_event_info_t)=nullptr;
    void onEvent(void (*f)(arduino_event_id_t,arduino_event_info_t)) { told=f; }
    void setScanMethod(int) {} bool reconnect() { return true; }
    void setMinSecurity(int) {} void persistent(bool) {} void setAutoReconnect(bool) {} void setScanTimeout(int) {}
};
inline FakeWifi WiFi;
inline void esp_wifi_scan_stop() {}
