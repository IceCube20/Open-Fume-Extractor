#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace ofe_rgb {

inline bool copy0Direct(uint16_t* framebuffer, int stride, int frame_height,
                        const uint16_t* tile, int x, int y, int w, int h,
                        uint16_t mask) {
  if (!framebuffer || !tile || stride <= 0 || frame_height <= 0 ||
      x < 0 || y < 0 || w <= 0 || h <= 0 || w > stride || h > frame_height ||
      x > stride - w || y > frame_height - h) return false;
  uint16_t* row = framebuffer + static_cast<size_t>(y) * stride + x;
  if (!mask && w == stride) {
    std::memcpy(row, tile, static_cast<size_t>(w) * h * sizeof(uint16_t));
  } else {
    for (int r = 0; r < h; ++r) {
      const uint16_t* source = tile + static_cast<size_t>(r) * w;
      if (!mask) std::memcpy(row, source, static_cast<size_t>(w) * sizeof(uint16_t));
      else for (int c = 0; c < w; ++c) row[c] = source[c] ^ mask;
      row += stride;
    }
  }
  return true;
}


} // namespace ofe_rgb
