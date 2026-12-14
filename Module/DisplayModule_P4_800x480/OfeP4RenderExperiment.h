#pragma once
#include <stdint.h>
#include <string.h>

// A single NVS byte: 0..5 = confirmed selection, 0x81..85 = unconfirmed boot.
// Failed triple trials return to DOUBLE_DIRECT; other failed trials to PARTIAL.
namespace ofe_p4_render {
constexpr uint8_t reference = 0;
constexpr uint8_t defaultMode = 4;
constexpr uint8_t trialBit = 0x80;
inline bool valid(uint8_t mode) { return mode <= 5; }
inline bool native(uint8_t mode) { return valid(mode) && mode != 0; }
inline bool direct(uint8_t mode) { return mode == 2 || mode == 4; }
inline bool triple(uint8_t mode) { return mode == 4 || mode == 5; }
inline uint8_t fallback(uint8_t mode) { return triple(mode) ? 2 : reference; }
inline uint8_t rotation(uint8_t mode) { return mode >= 2 && valid(mode) ? 0 : 2; }
inline uint8_t bootMode(uint8_t stored) { return valid(stored) ? stored : fallback(uint8_t(stored & ~trialBit)); }
inline uint8_t trial(uint8_t mode) { return native(mode) ? uint8_t(mode | trialBit) : reference; }
inline const char* name(uint8_t mode) {
  switch (mode) {
    case 1: return "DOUBLE_FULL 180deg";
    case 2: return "DOUBLE_DIRECT 0deg";
    case 3: return "DOUBLE_FULL 0deg";
    case 4: return "TRIPLE_DIRECT 0deg";
    case 5: return "TRIPLE_FULL 0deg";
    default: return "PARTIAL 180deg";
  }
}
inline bool parse(const char* arg, uint8_t& mode) {
  if (!arg) return false;
  while (*arg == ' ' || *arg == '\t') ++arg;
  if (!strcmp(arg, "reset")) { mode = reference; return true; }
  if (arg[0] >= '0' && arg[0] <= '5' && arg[1] == '\0') {
    mode = uint8_t(arg[0] - '0'); return true;
  }
  return false;
}
}
