#pragma once
#include "../../settings_store_native/stubs/Arduino.h"
namespace fake_audio { inline uint32_t now = 100, random = 1000; }
inline uint32_t millis() { return fake_audio::now; }
inline void delay(unsigned ms) { fake_audio::now += ms; }
inline uint32_t esp_random() { return ++fake_audio::random; }
