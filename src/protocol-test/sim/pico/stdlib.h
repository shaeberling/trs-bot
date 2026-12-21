#pragma once

// Stand-in for the Pico SDK header, with only what the firmware uses.
// See ../sim.cpp.

#include <stdint.h>

typedef unsigned int uint;

constexpr int PICO_ERROR_TIMEOUT = -1;
constexpr int GPIO_OUT = 1;
constexpr int GPIO_FUNC_PWM = 4;

void stdio_init_all();
bool stdio_usb_connected();
int getchar_timeout_us(uint32_t timeout_us);
uint64_t time_us_64();
void sleep_ms(uint32_t ms);

// Nothing to simulate for these.
inline void gpio_init(uint) {}
inline void gpio_set_dir(uint, bool) {}
inline void gpio_set_function(uint, int) {}
