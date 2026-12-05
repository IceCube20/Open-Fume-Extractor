#pragma once
#include <stdint.h>

// Separate command targets from entity readback. Profile IDs occupy 20..51.
namespace ofe_profile_targets {
constexpr uint8_t BANK_ENTITY = 98;
constexpr uint8_t BASE_ENTITY = 20;
constexpr uint8_t CHANNELS = 32;
inline uint32_t entityMask(uint8_t id) {
  return id >= BASE_ENTITY && id < BASE_ENTITY + CHANNELS
    ? uint32_t(1) << (id - BASE_ENTITY) : 0;
}
struct State {
  uint32_t known = 0;
  uint32_t on = 0;
  bool supported = false;
  void reset() { known = on = 0; supported = false; }
  void observe(uint32_t valid, uint32_t values) {
    known = valid; on = values & valid; supported = true;
  }
};
} // namespace ofe_profile_targets
