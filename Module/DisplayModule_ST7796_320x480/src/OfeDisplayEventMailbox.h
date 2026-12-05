#pragma once

#include <cstdint>
#include <freertos/FreeRTOS.h>

// Latest pending input wins, as before. Transport takes the complete pair before
// sending, so publication during send cannot be cleared by the older response.
class OfeDisplayEventMailbox {
 public:
  struct Event { uint8_t type; int16_t value; };
  void publish(uint8_t type, int16_t value) {
    const uint32_t packed = uint32_t(type) | (uint32_t(uint16_t(value)) << 8);
    portENTER_CRITICAL(&mux_);
    pending_ = packed;
    portEXIT_CRITICAL(&mux_);
  }
  Event take() {
    portENTER_CRITICAL(&mux_);
    const uint32_t packed = pending_;
    pending_ = 0;
    portEXIT_CRITICAL(&mux_);
    return {uint8_t(packed), int16_t(uint16_t(packed >> 8))};
  }
  void clear() {
    portENTER_CRITICAL(&mux_);
    pending_ = 0;
    portEXIT_CRITICAL(&mux_);
  }

 private:
  // Xtensa toolchains can report ATOMIC_INT_LOCK_FREE == 1. Protect only the
  // packed word; transport, allocation and rendering stay outside this lock.
  portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
  uint32_t pending_ = 0;
};
