#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

// GUI-task-only ownership + exact current coverage. Each LCD buffer carries
// conservative stale row spans relative to the newest submitted image.
// A pending/scan buffer is immutable; reading it for repair is permitted.
// No full-frame copy in steady state. Storage lives in PSRAM, never in the ISR.
template<int W, int H>
class OfeRgbHybridFrames {
 public:
  static_assert(W > 0 && W <= 65535 && H > 0 && H <= 65535, "bad raster");
  static constexpr int Words = (W + 31) / 32;
  struct Span { uint16_t left, right; };
  struct Storage {
    uint32_t covered[H][Words];
    Span fresh[H];
    Span stale[3][H];
  };
  bool begin(Storage* storage, uint16_t* front, uint16_t* back, uint16_t* third = nullptr) {
    if (!storage || !front || !back || front == back || (third && (third == front || third == back))) return fail();
    s_ = storage;
    buffers_[0] = front; buffers_[1] = back; buffers_[2] = third;
    count_ = third ? 3 : 2;
    front_ = latest_ = 0; pending_ = draw_ = -1;
    failed_ = prepared_ = changed_ = false;
    memset(s_, 0, sizeof(*s_));
    for (int y = 0; y < H; ++y) {
      clear(s_->fresh[y]);
      for (int i = 0; i < 3; ++i) clear(s_->stale[i][y]);
    }
    return true;
  }
  bool active() const { return s_ != nullptr; }
  bool pending() const { return pending_ >= 0; }
  uint32_t tick() const { return tick_; }
  bool fail() { failed_ = true; return false; }
  bool healthy() const { return active() && !failed_; }
  uint16_t* acquire() {
    if (!healthy() || prepared_) return nullptr;
    if (draw_ >= 0) return buffers_[draw_];
    for (int i = 0; i < count_; ++i) {
      if (i != front_ && i != pending_) { draw_ = i; return buffers_[i]; }
    }
    return nullptr;
  }
  bool damage(int x, int y, int w, int h) {
    if (!healthy() || draw_ < 0 || prepared_ || w <= 0 || h <= 0 || x < 0 || y < 0 || w > W || h > H || x > W-w || y > H-h) return fail();
    changed_ = true;
    const int right = x+w;
    for (int row = y; row < y+h; ++row) {
      merge(s_->fresh[row], x, right);
      for (int word = x/32; word <= (right-1)/32; ++word) {
        const int base = word*32;
        s_->covered[row][word] |= mask(x > base ? x-base : 0, right < base+32 ? right-base : 32);
      }
    }
    return true;
  }
  // Repair only pixels not overwritten by this refresh, from the latest
  // image (which can still be queued). Never write either protected buffer.
  bool prepare(size_t& bytes) {
    bytes = 0;
    if (!healthy() || draw_ < 0 || draw_ == latest_ || draw_ == front_ || draw_ == pending_ || prepared_ || !changed_) return fail();
    for (int y = 0; y < H; ++y) {
      const Span old = s_->stale[draw_][y];
      if (old.left >= old.right) continue;
      if (s_->fresh[y].left >= s_->fresh[y].right) {
        bytes += copyRun(y, old.left, old.right);
        continue;
      }
      int run_left = -1, run_right = -1;
      for (int word = old.left/32; word <= (old.right-1)/32; ++word) {
        const int base = word*32;
        uint32_t missing = ~s_->covered[y][word] & mask(old.left > base ? old.left-base : 0,
                                                         old.right < base+32 ? old.right-base : 32);
        while (missing) {
          const int first = __builtin_ctz(missing);
          const uint32_t inv = ~(missing >> first);
          const int n = inv ? __builtin_ctz(inv) : 32;
          const int start = base+first, end = start+n;
          if (start != run_right) { bytes += copyRun(y, run_left, run_right); run_left = start; }
          run_right = end;
          missing &= ~mask(first, first+n);
        }
      }
      bytes += copyRun(y, run_left, run_right);
    }
    prepared_ = true;
    return true;
  }
  const uint16_t* ready() const {
    return healthy() && prepared_ && draw_ >= 0 && !pending() && draw_ != front_ ? buffers_[draw_] : nullptr;
  }
  // Call ONLY after driver accepted the prepared frame. Snapshot the epoch
  // after driver submission, before bookkeeping, just like original sync.
  bool submitted(uint32_t epoch, uint32_t tick) {
    if (!ready()) return fail();
    pending_ = latest_ = draw_;
    epoch_ = epoch; tick_ = tick;
    for (int y = 0; y < H; ++y) {
      clear(s_->stale[draw_][y]);
      const Span fresh = s_->fresh[y];
      if (fresh.left >= fresh.right) continue;
      for (int i = 0; i < count_; ++i) if (i != draw_) merge(s_->stale[i][y], fresh.left, fresh.right);
      memset(s_->covered[y], 0, sizeof(s_->covered[y]));
      clear(s_->fresh[y]);
    }
    draw_ = -1; prepared_ = changed_ = false;
    return true;
  }
  bool retire(uint32_t epoch) {
    if (!healthy()) return false;
    if (!pending()) return true;
    if (epoch == epoch_) return false;
    front_ = pending_; pending_ = -1;
    return true;
  }
 private:
  static void clear(Span& s) { s.left = W; s.right = 0; }
  static void merge(Span& s, int l, int r) {
    if (l < s.left) s.left = static_cast<uint16_t>(l);
    if (r > s.right) s.right = static_cast<uint16_t>(r);
  }
  static uint32_t mask(int l, int r) { return (UINT32_MAX << l) & (r == 32 ? UINT32_MAX : ((uint32_t(1)<<r)-1)); }
  size_t copyRun(int y, int l, int r) {
    if (l < 0 || l >= r) return 0;
    const size_t n = static_cast<size_t>(r-l)*sizeof(uint16_t);
    const size_t offset = static_cast<size_t>(y)*W+l;
    memcpy(buffers_[draw_]+offset, buffers_[latest_]+offset, n);
    return n;
  }
  Storage* s_ = nullptr;
  uint16_t* buffers_[3] = {};
  int count_ = 0, front_ = -1, pending_ = -1, draw_ = -1, latest_ = -1;
  uint32_t epoch_ = 0, tick_ = 0;
  bool failed_ = false, prepared_ = false, changed_ = false;
};
