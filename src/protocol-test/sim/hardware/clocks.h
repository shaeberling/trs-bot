#pragma once

// Stand-in for the Pico SDK header. See ../sim.cpp.

#include "pico/stdlib.h"

constexpr int clk_sys = 0;

inline uint32_t clock_get_hz(int) { return 150'000'000; }
