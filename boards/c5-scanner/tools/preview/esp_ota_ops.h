// Host stand-ins for the two firmwares of a dongle. fakeTwin: there is another one.
#pragma once
#include <cstdint>
#define ESP_OK 0
struct esp_partition_t { int slot; };
struct esp_app_desc_t { int magic; };
inline bool fakeTwin=false;
inline int fakeBoot=0, fakeRestarts=0;
inline const esp_partition_t fakeSlots[2]={{0},{1}};
inline const esp_partition_t *esp_ota_get_running_partition() { return &fakeSlots[0]; }
inline const esp_partition_t *esp_ota_get_next_update_partition(const esp_partition_t *) { return &fakeSlots[fakeTwin]; }
inline int esp_ota_get_partition_description(const esp_partition_t *,esp_app_desc_t *) { return ESP_OK; }
inline int esp_ota_set_boot_partition(const esp_partition_t *p) { fakeBoot=p->slot; return ESP_OK; }
inline void esp_restart() { ++fakeRestarts; }
