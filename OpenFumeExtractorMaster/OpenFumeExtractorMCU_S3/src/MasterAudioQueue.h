#pragma once
#include <atomic>
#include <stdint.h>

namespace ofe_audio {
constexpr uint8_t STARTUP_PRIORITY = 2, CRITICAL_PRIORITY = 5;
inline uint8_t priority(uint32_t code) { return uint8_t(code >> 16); }
inline bool preempts(uint32_t current, uint32_t next) {
  return next && priority(next) >= priority(current) &&
    (priority(current) != STARTUP_PRIORITY || priority(next) >= CRITICAL_PRIORITY);
}

// Boot gets its own slot: initial warnings/errors follow the melody instead of
// overwriting it. Critical alarms can still preempt it. Both slots are bounded.
class PendingSounds {
public:
  bool push(uint32_t code) {
    if (priority(code) == STARTUP_PRIORITY) { startup_.store(code); return true; }
    uint32_t previous = regular_.load();
    do { if (priority(previous) > priority(code)) return false; }
    while (!regular_.compare_exchange_weak(previous, code));
    return true;
  }
  uint32_t take() {
    const uint32_t startup = startup_.exchange(0);
    return startup ? startup : regular_.exchange(0);
  }
  uint32_t next() const { return regular_.load(); }
  void clear() { startup_.store(0); regular_.store(0); }
  void discardLower(uint32_t code) {
    uint32_t queued = regular_.load();
    if (queued && priority(queued) < priority(code)) regular_.compare_exchange_strong(queued, 0);
  }
private:
  std::atomic<uint32_t> startup_{0}, regular_{0};
};
} // namespace ofe_audio
