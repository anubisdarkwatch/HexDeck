#pragma once
// Shared state between the scanner loop and the T-Dongle screen.
#include <cstdint>

constexpr const char *Version="2.8.0";
constexpr int MaxNets=128;

struct Net {
    uint8_t bssid[6];
    uint8_t channel;
    int8_t rssi;
    uint8_t auth;          // wifi_auth_mode_t
    char ssid[33];
    bool wps;
    bool old;              // heard in the survey before, not in this one
};

// What the radio is doing. Everything but Scan is asked for by a HEXDECK 2.0.
enum class Mode : uint8_t { Scan, Sniff, Sniff5, Drones, Zigbee, Track, Names, Names5, DronesFar, Cameras, Waves, Waves5, Video };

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
    uint32_t linkAt=0;      // millis() of the last scan or mode request
    Mode mode=Mode::Scan;
    uint32_t modeAt=0;      // millis() when the mode began
    uint8_t channel=0;      // being listened to
    uint32_t heard=0;       // frames since the mode began
    uint32_t alerts=0;      // deauths, Remote ID messages or camera signs
    uint32_t alertAt=0;     // millis() of the last one
    int trackRssi=-128;
    int8_t level[16]{};     // energy per 802.15.4 channel, dBm
    uint16_t mesh[12]{};    // PAN IDs heard
    int meshCount=0;
    uint8_t air=0;          // Bluetooth: 1 can be found, 2 a HEXDECK is joining, 3 linked, 4 no advert
    uint32_t late=0, refused=0, restarts=0;  // channels that hung, channels not allowed, Wi-Fi restarts
    bool joining=false;
    uint8_t share=0;        // of two scanners: 1 this one takes 2.4 GHz, 2 it takes 5 GHz, 0 everything
    uint8_t wave[100]{};    // the last spectrum sweep
    uint32_t waves=0;       // sweeps so far
    uint16_t videoMhz=0;    // analog video: the best of the last round, 0 for none
    uint8_t videoDb=0, videoSure=0, videoLines=0;    // its strength, 1 possible or 2 certain, and 52 or 62: 525 or 625 lines
    bool gps=false;         // a GPS receiver is being relayed
};
extern ScanState state;

inline bool linked(uint32_t now) { return state.host[0] && now-state.linkAt<30000; }
