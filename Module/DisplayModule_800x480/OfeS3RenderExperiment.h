#pragma once
#include <stdint.h>
#include <string.h>

// A single NVS byte: 0..8 = confirmed selection, 0x81..88 = unconfirmed boot.
// Failed native triple trials return to DOUBLE_DIRECT; hybrid and other trials to PARTIAL.
namespace ofe_s3_render {
constexpr uint8_t reference = 0;
constexpr uint8_t defaultMode = 8;
constexpr uint8_t defaultTile = 40;
constexpr uint8_t trialBit = 0x80;
inline bool valid(uint8_t mode) { return mode <= 8; }
inline bool native(uint8_t mode) { return mode >= 1 && mode <= 5; }
inline bool direct(uint8_t mode) { return mode == 2 || mode == 4; }
inline bool hybrid(uint8_t mode) { return mode >= 6 && mode <= 8; }
inline bool guarded(uint8_t mode) { return native(mode) || hybrid(mode); }
inline bool triple(uint8_t mode) { return mode == 4 || mode == 5 || mode == 7 || mode == 8; }
inline uint8_t fallback(uint8_t mode) { return native(mode) && triple(mode) ? 2 : reference; }
inline uint8_t rotation(uint8_t mode) { return mode >= 2 && mode <= 7 ? 0 : 2; }
inline uint8_t bootMode(uint8_t stored) { return valid(stored) ? stored : fallback(uint8_t(stored & ~trialBit)); }
inline uint8_t trial(uint8_t mode) { return guarded(mode) ? uint8_t(mode | trialBit) : reference; }
inline const char* name(uint8_t mode) {
  switch (mode) {
    case 1: return "DOUBLE_FULL 180deg";
    case 2: return "DOUBLE_DIRECT 0deg";
    case 3: return "DOUBLE_FULL 0deg";
    case 4: return "TRIPLE_DIRECT 0deg";
    case 5: return "TRIPLE_FULL 0deg";
    case 6: return "DOUBLE_PARTIAL 0deg";
    case 7: return "TRIPLE_PARTIAL 0deg";
    case 8: return "TRIPLE_PARTIAL 180deg";
    default: return "PARTIAL 180deg";
  }
}
inline bool parse(const char* arg, uint8_t& mode) {
  if (!arg) return false;
  while (*arg == ' ' || *arg == '\t') ++arg;
  if (!strcmp(arg, "reset")) { mode = reference; return true; }
  if (arg[0] >= '0' && arg[0] <= '8' && arg[1] == '\0') {
    mode = uint8_t(arg[0] - '0'); return true;
  }
  return false;
}
inline bool validTile(uint8_t lines) { return lines == 0 || lines == 10 || lines == 16 || lines == 20 || lines == 24 || lines == 32 || lines == 40; }
inline bool parseTile(const char* arg, uint8_t& lines) {
  if (!arg) return false;
  while (*arg == ' ' || *arg == '\t') ++arg;
  if (!strcmp(arg, "reset") || !strcmp(arg, "auto")) { lines = 0; return true; }
  if (arg[0] < '1' || arg[0] > '9' || arg[1] < '0' || arg[1] > '9' || arg[2] != '\0') return false;
  const uint8_t n = uint8_t((arg[0]-'0')*10 + arg[1]-'0');
  if (!validTile(n)) return false;
  lines = n; return true;
}
}
