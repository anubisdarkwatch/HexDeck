#pragma once
// The CrowPanel's Wi-Fi and Bluetooth live in an ESP32-C6 that runs Espressif's
// ESP-Hosted firmware. Boards left the factory with older versions of it. This
// file tells which one is there, keeps notes about the last login for the
// Update screen, and can bring the C6 to the version this build expects.
// The new firmware goes into the C6's second slot and is only used once it is
// complete, so a broken transfer leaves the old one in place.
#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp32-hal-hosted.h>
#include <esp_heap_caps.h>
#include <mbedtls/sha256.h>
#include <miniz.h>
#include <atomic>
#include "C6Image.h"

namespace c6 {
enum class State { Idle, Working, Done, Failed };
inline std::atomic<State> state{State::Idle};
inline std::atomic<int> percent{0};
inline const char *problem="";

inline bool version(uint32_t v[3]) {
    v[0]=v[1]=v[2]=0;
    if (!hostedIsInitialized()) return false;
    hostedGetSlaveVersion(&v[0],&v[1],&v[2]);
    return true;
}
// A C6 too old to tell its version reports 0.0.0.
inline bool outdated() {
    uint32_t v[3];
    if (!version(v)) return false;
    for (int i=0;i<3;++i) if (v[i]!=ImageVersion[i]) return v[i]<ImageVersion[i];
    return false;
}

// ---- notes about the last login ----
inline bool tried=false, started=false, nudged=false, asked=false;
inline int code=0;
inline std::atomic<int> events{0}, reason{0};
inline void fresh() { tried=true; started=nudged=asked=false; code=0; events=reason=0; }
// The login waits for the C6's word that Wi-Fi has started. If that message got
// lost, scans still work but no login ever begins, so say it on its behalf.
inline void wake() {
    for (int i=0;i<50 && !WiFi.STA.started();++i) delay(10);
    started=WiFi.STA.started();
    if (started) return;
    nudged=true;
    esp_event_post(WIFI_EVENT,WIFI_EVENT_STA_START,nullptr,0,pdMS_TO_TICKS(100));
}
inline void answered(bool ok) {
    asked=ok; code=ok?0:int(esp_wifi_connect());
}

// ---- the update ----
inline void fail(const char *why) { problem=why; state=State::Failed; }
inline uint8_t *unpack() {
    auto *raw=static_cast<uint8_t*>(heap_caps_malloc(ImageSize,MALLOC_CAP_SPIRAM));
    auto *t=static_cast<tinfl_decompressor*>(heap_caps_malloc(sizeof(tinfl_decompressor),MALLOC_CAP_8BIT));
    bool ok=raw && t;
    if (ok) {
        tinfl_init(t);
        size_t in=sizeof(imagePacked), out=ImageSize;
        ok=tinfl_decompress(t,imagePacked,&in,raw,raw,&out,TINFL_FLAG_PARSE_ZLIB_HEADER|TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF)==TINFL_STATUS_DONE
           && out==ImageSize;
    }
    heap_caps_free(t);
    uint8_t digest[32];
    if (ok) ok=!mbedtls_sha256(raw,ImageSize,digest,0) && !memcmp(digest,ImageDigest,32);
    if (!ok) { heap_caps_free(raw); return nullptr; }
    return raw;
}
inline void work(void*) {
    uint8_t *raw=unpack();
    if (!raw) fail("The new firmware could not be unpacked.");
    else if (!hostedBeginUpdate()) fail("The Wi-Fi chip did not accept an update.");
    else {
        constexpr uint32_t Piece=1400;               // one packet on the wire
        uint32_t at=0;
        for (;at<ImageSize;) {
            const uint32_t n=std::min(Piece,ImageSize-at);
            if (!hostedWriteUpdate(raw+at,n)) break;
            at+=n; percent=at*100ull/ImageSize;
            if (at/Piece%16==0) delay(1);
        }
        const bool whole=at==ImageSize, ended=hostedEndUpdate();
        if (!whole) fail("The transfer broke off. Nothing was changed.");
        else if (!ended) fail("The Wi-Fi chip rejected the new firmware.");
        else if (!hostedActivateUpdate()) fail("The new firmware could not be started.");
        else state=State::Done;
    }
    heap_caps_free(raw);
    vTaskDelete(nullptr);
}
inline void begin() {
    if (state==State::Working) return;
    percent=0; state=State::Working;
    if (xTaskCreate(work,"c6-update",8192,nullptr,2,nullptr)!=pdPASS) fail("Not enough memory. Restart and try again.");
}
}
