#pragma once

// Stand-in for the Pico SDK header. See ../sim.cpp.

#include "pico/stdlib.h"

inline uint pwm_gpio_to_slice_num(uint gpio) { return (gpio / 2) % 8; }
inline void pwm_set_enabled(uint, bool) {}

void pwm_set_wrap(uint slice, uint16_t wrap);
void pwm_set_gpio_level(uint gpio, uint16_t level);
