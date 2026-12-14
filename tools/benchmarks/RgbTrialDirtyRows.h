#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

// Task-only damage map: row spans also cover overlapping/adjacent LVGL tiles.
template <int Width, int Height>
class RgbTrialDirtyRows {
 public:
  RgbTrialDirtyRows() { clear(); }
  void clear() {
    for (int y = 0; y < Height; ++y) { left_[y] = Width; right_[y] = 0; }
  }
  void add(int x, int y, int w, int h) {
    if (w <= 0 || h <= 0) return;
    int x2 = x + w, y2 = y + h;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x2 > Width) x2 = Width;
    if (y2 > Height) y2 = Height;
    if (x >= x2 || y >= y2) return;
    for (; y < y2; ++y) {
      if (x < left_[y]) left_[y] = static_cast<uint16_t>(x);
      if (x2 > right_[y]) right_[y] = static_cast<uint16_t>(x2);
    }
  }
  size_t copy(uint16_t* dst, const uint16_t* src) const {
    size_t bytes = 0;
    for (int y = 0; y < Height; ++y) {
      if (left_[y] >= right_[y]) continue;
      const size_t n = (right_[y] - left_[y]) * sizeof(uint16_t);
      memcpy(dst + y * Width + left_[y], src + y * Width + left_[y], n);
      bytes += n;
    }
    return bytes;
  }
 private:
  uint16_t left_[Height], right_[Height];
};
