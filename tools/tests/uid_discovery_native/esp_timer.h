#pragma once
#include <cstdint>
inline uint64_t test_clock_us = 1000000;
inline int64_t esp_timer_get_time() { return static_cast<int64_t>(test_clock_us); }
