#pragma once
#include <stdint.h>
#include <string.h>

namespace ofe_p4_fine {
// No heap allocations or timer changes outside the GUI lock.
inline bool parseRefresh(const char* arg, uint32_t default_ms, uint32_t& result) {
  if (!arg) return false;
  while (*arg == ' ' || *arg == '\t') ++arg;
  if (!strcmp(arg, "reset")) { result = default_ms; return true; }
  if (*arg < '0' || *arg > '9') return false;
  uint32_t value = 0;
  while (*arg >= '0' && *arg <= '9') {
    value = value * 10U + uint32_t(*arg++ - '0');
    if (value > 33U) return false;
  }
  if (*arg || value < 8U) return false;
  result = value;
  return true;
}

// Timestamp intervals are task-observed, NOT VSYNC timestamps. Unsigned
// subtraction handles micros() wrap; count, not a zero timestamp, marks first.
struct Intervals {
  uint32_t count = 0, last = 0, min_us = 0, max_us = 0, over25ms = 0, over35ms = 0;
  uint64_t sum_us = 0;
  void note(uint32_t now) {
    if (count) {
      const uint32_t delta = now - last;
      if (count == 1 || delta < min_us) min_us = delta;
      if (delta > max_us) max_us = delta;
      sum_us += delta;
      if (delta > 25000U) ++over25ms;
      if (delta > 35000U) ++over35ms;
    }
    last = now;
    ++count;
  }
  double avgMs() const { return count > 1 ? double(sum_us) / (1000.0 * (count - 1)) : 0.0; }
};

// Pure diagnostics; does not decide whether a framebuffer can be released.
// Track pending independently of window resets. A no-op drain must not count
// as a completed frame. Only successful driver waits can confirm a submission.
struct FrameDiagnostics {
  bool pending = false, pendingMeasured = false;
  Intervals submitted{}, confirmed{};
  void submit(uint32_t now, bool async, bool measure) {
    pending = async;
    pendingMeasured = async && measure;
    if (measure) {
      submitted.note(now);
      if (!async) confirmed.note(now);
    }
  }
  void retire(uint32_t now, bool measure) {
    if (!pending) return;
    pending = false;
    if (measure && pendingMeasured) confirmed.note(now);
    pendingMeasured = false;
  }
  void resetWindow() { submitted = Intervals{}; confirmed = Intervals{}; pendingMeasured = false; }
};
}
