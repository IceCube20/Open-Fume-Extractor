#pragma once
#include <stdint.h>

// GUI-task-owned state. A submit is never overwritten by another submit until
// a strictly newer LCD bounce completion epoch has been observed. The ISR
// never touches this state. On failure it is poisoned until the next boot.
class OfeRgbTripleOwnership {
 public:
  bool begin(uint8_t* first, uint8_t* second, uint8_t* third) {
    if (!first || !second || !third || first == second || first == third || second == third)
      return fail();
    buffers_[0] = first; buffers_[1] = second; buffers_[2] = third;
    front_ = third; pending_ = nullptr; next_ = 0; failed_ = false;
    return true;
  }
  bool active() const { return buffers_[0] != nullptr; }
  bool canDraw(const uint8_t* p) const {
    return active() && !failed_ && p && p == buffers_[next_] && p != front_ && p != pending_;
  }
  bool canSubmit(const uint8_t* p) const { return canDraw(p) && !pending_; }
  bool submitted(uint8_t* p, uint32_t epoch, uint32_t tick) {
    if (!canSubmit(p)) return fail();
    pending_ = p; epoch_ = epoch; tick_ = tick;
    next_ = (next_ + 1U) % 3U;
    return true;
  }
  bool retire(uint32_t epoch) {
    if (failed_) return false;
    if (!pending_) return true;
    if (epoch == epoch_) return false;
    front_ = pending_; pending_ = nullptr;
    return true;
  }
  bool pending() const { return pending_ != nullptr; }
  uint32_t tick() const { return tick_; }
  bool fail() { failed_ = true; return false; }
 private:
  uint8_t* buffers_[3] = {};
  uint8_t* front_ = nullptr;
  uint8_t* pending_ = nullptr;
  uint32_t epoch_ = 0, tick_ = 0;
  uint8_t next_ = 0;
  bool failed_ = false;
};
