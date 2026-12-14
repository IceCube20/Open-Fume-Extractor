#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

// Task-only storage. Exact coverage is necessary: subtracting bounding boxes
// would lose old changes in gaps between disjoint LVGL rectangles.
template <int Width, int Height>
class RgbTrialDeferredRows {
 public:
  static_assert(Width > 0 && Width <= 65535 && Height > 0 && Height <= 65535, "Invalid raster");
  static constexpr int Words = (Width + 31) / 32;
  struct Storage {
    uint32_t covered[Height][Words];
    uint16_t old_left[Height], old_right[Height];
    uint16_t new_left[Height], new_right[Height];
  };
  struct Stats { size_t copied = 0, skipped = 0; };
  bool pending() const { return pending_; }

  void begin(Storage* storage) {
    s_ = storage;
    pending_ = changed_ = false;
    memset(s_, 0, sizeof(Storage));
    for (int y = 0; y < Height; ++y) s_->old_left[y] = s_->new_left[y] = Width;
  }
  void add(int x, int y, int w, int h) {
    if (w <= 0 || h <= 0) return;
    // Clip without signed overflow even when testing malformed rectangles.
    int64_t end_x = static_cast<int64_t>(x) + w, end_y = static_cast<int64_t>(y) + h;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (end_x > Width) end_x = Width;
    if (end_y > Height) end_y = Height;
    if (x >= end_x || y >= end_y) return;
    changed_ = true;
    const int right = static_cast<int>(end_x), bottom = static_cast<int>(end_y);
    for (; y < bottom; ++y) {
      if (x < s_->new_left[y]) s_->new_left[y] = static_cast<uint16_t>(x);
      if (right > s_->new_right[y]) s_->new_right[y] = static_cast<uint16_t>(right);
      for (int word = x / 32; word <= (right - 1) / 32; ++word) {
        const int base = word * 32;
        s_->covered[y][word] |= mask(x > base ? x - base : 0, right < base + 32 ? right - base : 32);
      }
    }
  }

  Stats repair(uint16_t* back, const uint16_t* front) {
    Stats stats;
    if (!pending_) return stats;
    for (int y = 0; y < Height; ++y) {
      const int left = s_->old_left[y], right = s_->old_right[y];
      if (left >= right) continue;
      const size_t candidate = static_cast<size_t>(right - left) * sizeof(uint16_t);
      size_t copied = 0;
      int run_left = -1, run_right = -1;
      for (int word = left / 32; word <= (right - 1) / 32; ++word) {
        const int base = word * 32;
        uint32_t missing = ~s_->covered[y][word] & mask(left > base ? left - base : 0,
                                                       right < base + 32 ? right - base : 32);
        while (missing) {
          const int first = trailingZeros(missing);
          const uint32_t inverted = ~(missing >> first);
          const int count = inverted ? trailingZeros(inverted) : 32;
          const int start = base + first, end = start + count;
          if (start != run_right) {
            copied += copyRun(back, front, y, run_left, run_right);
            run_left = start;
          }
          run_right = end;
          missing &= ~mask(first, first + count);
        }
      }
      copied += copyRun(back, front, y, run_left, run_right);
      stats.copied += copied;
      stats.skipped += candidate - copied;
      s_->old_left[y] = Width;
      s_->old_right[y] = 0;
    }
    pending_ = false;
    return stats;
  }

  // Only after ownership handoff: the released buffer lacks exactly the current
  // frame's changes. Keeping a conservative row span here is safe; coverage above
  // must be exact so newly rendered pixels are never overwritten by the repair.
  void finish() {
    pending_ = changed_;
    changed_ = false;
    memcpy(s_->old_left, s_->new_left, sizeof(s_->old_left));
    memcpy(s_->old_right, s_->new_right, sizeof(s_->old_right));
    memset(s_->covered, 0, sizeof(s_->covered));
    for (int y = 0; y < Height; ++y) { s_->new_left[y] = Width; s_->new_right[y] = 0; }
  }

 private:
  static uint32_t mask(int left, int right) {
    return (UINT32_MAX << left) & (right == 32 ? UINT32_MAX : ((uint32_t(1) << right) - 1));
  }
  static int trailingZeros(uint32_t value) {
#if defined(__GNUC__)
    return __builtin_ctz(value);
#else
    int n = 0;
    while (!(value & 1U)) { ++n; value >>= 1; }
    return n;
#endif
  }
  static size_t copyRun(uint16_t* dst, const uint16_t* src, int y, int left, int right) {
    if (left < 0 || left >= right) return 0;
    const size_t n = static_cast<size_t>(right - left) * sizeof(uint16_t);
    memcpy(dst + y * Width + left, src + y * Width + left, n);
    return n;
  }
  Storage* s_ = nullptr;
  bool pending_ = false, changed_ = false;
};
