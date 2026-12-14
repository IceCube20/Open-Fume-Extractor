#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace ofe_rgb_trial {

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

// Only for LVGL PARTIAL tiles whose storage is exclusively owned until flush_ready.
// The tile is deliberately modified; visible/queued framebuffers are never inputs.
template <typename Rotate>
bool copy180Bulk(uint16_t* framebuffer, int stride, int frame_height,
                 uint16_t* tile, int x, int y, int w, int h,
                 uint16_t mask, Rotate rotate) {
  if (!framebuffer || !tile || stride <= 0 || frame_height <= 0 ||
      x < 0 || y < 0 || w <= 0 || h <= 0 || w > stride || h > frame_height ||
      x > stride - w || y > frame_height - h) return false;
  rotate(tile, static_cast<uint32_t>(w) * h, mask);
  uint16_t* row = framebuffer + static_cast<size_t>(y) * stride + x;
  if (w == stride) {
    std::memcpy(row, tile, static_cast<size_t>(w) * h * sizeof(uint16_t));
  } else {
    for (int r = 0; r < h; ++r) {
      std::memcpy(row, tile + static_cast<size_t>(r) * w,
                  static_cast<size_t>(w) * sizeof(uint16_t));
      row += stride;
    }
  }
  return true;
}

} // namespace ofe_rgb_trial
