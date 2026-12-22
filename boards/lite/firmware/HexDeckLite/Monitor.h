#pragma once
#include <cstdint>

struct WatchHistory {
    unsigned checks=0, missed=0, channelChanges=0;
    int channel=0, oldChannel=0, signal=0;
    uint32_t lastSeen=0;
    void observe(bool seen,int newChannel,int rssi,uint32_t now) {
        ++checks;
        if (!seen) { ++missed; return; }
        if (channel && newChannel && channel!=newChannel) {
            ++channelChanges; oldChannel=channel;
        }
        channel=newChannel; signal=rssi; missed=0; lastSeen=now;
    }
};
inline bool timeDue(uint32_t now,uint32_t deadline) {
    return static_cast<int32_t>(now-deadline)>=0;
}
