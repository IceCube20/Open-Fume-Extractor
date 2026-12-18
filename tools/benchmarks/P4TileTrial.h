#pragma once
#include <cstdint>
#include <cstring>

namespace ofe_p4_tiles {
// COM15 measurements showed about 40 KiB of later startup consumption.
constexpr uint32_t late_startup_reserve = 48U * 1024U;

inline bool parse(const char* text, uint32_t& lines) {
  if (!text) return false;
  for (uint32_t candidate = 60; candidate <= 80; candidate += 4) {
    const char expected[] = {static_cast<char>('0' + candidate / 10),
                             static_cast<char>('0' + candidate % 10), 0};
    if (std::strcmp(text, expected) == 0) { lines = candidate; return true; }
  }
  return false;
}

inline bool selection(uint32_t width, uint32_t lines, uint32_t capacity, uint32_t& bytes) {
  if (!width || lines < 60 || lines > 80 || lines % 4 || width > UINT32_MAX / (lines * 2U)) return false;
  const uint32_t size = width * lines * 2U;
  if (size > capacity || size % 128U) return false;
  bytes = size;
  return true;
}
} // namespace ofe_p4_tiles
