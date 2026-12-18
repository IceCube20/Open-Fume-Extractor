#pragma once
#include <stdint.h>

namespace ofe_wifi_signal {
inline uint8_t levelFor(int rssi) {
  return rssi >= -60 ? 3 : rssi >= -75 ? 2 : 1;
}

class Indicator {
 public:
  bool sample(bool connected, int rssi) {
    uint8_t next = 0;
    if (connected && rssi < 0 && rssi >= -127) {
      next = level_;
      if (!next) next = levelFor(rssi);
      else {
        // Three dB hysteresis avoids redrawing near a reception threshold.
        while (next < 3 && rssi >= (next == 1 ? -72 : -57)) ++next;
        while (next > 1 && rssi < (next == 3 ? -63 : -78)) --next;
      }
    }
    const bool changed = next != level_;
    level_ = next;
    return changed;
  }
  uint8_t level() const { return level_; }
 private:
  uint8_t level_ = 0;
};
}
