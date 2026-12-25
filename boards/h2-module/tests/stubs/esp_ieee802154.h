#pragma once
#include <cstdint>
typedef int esp_err_t;
#define ESP_OK 0
struct esp_ieee802154_frame_info_t { int8_t rssi; };
extern int radioOn, radioChannel;
extern "C" void esp_ieee802154_receive_done(uint8_t*,esp_ieee802154_frame_info_t*);
extern "C" void esp_ieee802154_energy_detect_done(int8_t);
inline esp_err_t esp_ieee802154_enable() { ++radioOn; return ESP_OK; }
inline esp_err_t esp_ieee802154_disable() { --radioOn; return ESP_OK; }
inline void esp_ieee802154_set_promiscuous(bool) {}
inline void esp_ieee802154_set_rx_when_idle(bool) {}
inline void esp_ieee802154_sleep() {}
inline void esp_ieee802154_receive() {}
inline void esp_ieee802154_set_channel(uint8_t c) { radioChannel=c; }
inline void esp_ieee802154_energy_detect(uint32_t) { esp_ieee802154_energy_detect_done(-90+radioChannel); }
inline void esp_ieee802154_receive_handle_done(uint8_t*) {}
