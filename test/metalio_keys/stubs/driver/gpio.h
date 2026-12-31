#pragma once
#include_next <driver/gpio.h>
constexpr gpio_num_t GPIO_NUM_2 = 2;
inline void esp_restart() { std::abort(); }
