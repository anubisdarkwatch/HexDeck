#pragma once
#include "../Arduino.h"
typedef void *esp_ping_handle_t;
struct esp_ping_config_t { int target_addr,count,timeout_ms; };
#define ESP_PING_DEFAULT_CONFIG() esp_ping_config_t{}
struct esp_ping_callbacks_t { void (*on_ping_success)(void*,void*); void (*on_ping_end)(void*,void*); };
enum { ESP_PING_PROF_TIMEGAP, ESP_OK };
inline void esp_ping_get_profile(void*,int,void*,int) {}
inline void esp_ping_delete_session(void*) {}
inline int esp_ping_new_session(void*,void*,void**) { return -1; }
inline int esp_ping_start(void*) { return -1; }
inline bool ipaddr_aton(const char*,int*) { return false; }
