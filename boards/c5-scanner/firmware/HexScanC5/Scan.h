#pragma once
// Shared state between the scanner loop and the T-Dongle screen.
#include <cstdint>

constexpr const char *Version="1.0.0";
constexpr int MaxNets=128;

struct Net {
    uint8_t bssid[6];
    uint8_t channel;
    int8_t rssi;
    uint8_t auth;          // wifi_auth_mode_t
    char ssid[33];
};

struct ScanState {
    Net nets[MaxNets];
    int count=0;            // networks in the last finished scan (strongest first)
    int band24=0, band5=0;  // of those, per band
    uint32_t seq=0;         // finished scans since boot
    bool scanning=false;
    uint32_t startedAt=0;   // millis() when the current scan began
    uint32_t lastDuration=6000;
    uint32_t finishedAt=0;
    char host[24]="";       // name of the last HEXDECK that asked for a scan
    uint32_t hostAt=0;      // millis() of that request
};
extern ScanState state;

inline bool linked(uint32_t now) { return state.host[0] && now-state.hostAt<30000; }
