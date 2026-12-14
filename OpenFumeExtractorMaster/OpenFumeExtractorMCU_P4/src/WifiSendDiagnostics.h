#pragma once
#include <stdint.h>

namespace ofe_wifi {
struct SendFailures {
  uint32_t count = 0, last_ms = 0;
  int32_t error = 0;
  uint8_t kind = 0, command = 0, sequence = 0;

  void note(uint32_t now_ms, int32_t code, uint8_t packet_kind,
            uint8_t cmd, uint8_t seq) {
    if (count != UINT32_MAX) ++count;
    last_ms = now_ms; error = code; kind = packet_kind;
    command = cmd; sequence = seq;
  }
};
} // namespace ofe_wifi
