#pragma once
enum gpio_num_t : int {};
enum gpio_drive_cap_t { GPIO_DRIVE_CAP_3=3 };
inline int gpio_set_drive_capability(gpio_num_t,gpio_drive_cap_t) { return 0; }
