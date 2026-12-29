#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace ofe_p4_timer_diag {

constexpr uint32_t kSchema = 0x544d4401U;
constexpr uint32_t kPeriodUs = 50000;
constexpr uint32_t kGapUs = 100000;
constexpr uint32_t kSkewUs = 5000;
enum Flag : uint32_t {
  ClockBackwards = 1U, ClockSkew = 2U, IrqGap = 4U,
  Tick0Stalled = 8U, Tick1Stalled = 16U, RearmFailed = 32U
};

// Only 32-bit words: atomic publication needs no 64-bit lock or shared mutex.
struct Snapshot {
  uint32_t schema, firmware, samples, irq_core, tick_hz;
  uint32_t hardware_lo, hardware_hi, system_lo, system_hi;
  uint32_t delta_hardware_us, delta_system_us;
  uint32_t ticks[2], delta_ticks[2], stalled_us[2], max_stalled_us[2];
  uint32_t max_irq_gap_us, max_clock_skew_us, flags, sticky_flags, anomaly_samples;
  uint32_t fault_sample, fault_hardware_lo, fault_hardware_hi;
  uint32_t fault_system_lo, fault_system_hi, fault_flags, rearm_error;
};
static_assert(sizeof(Snapshot) % sizeof(uint32_t) == 0, "Word-aligned diagnostic record");
constexpr size_t kWords = sizeof(Snapshot) / sizeof(uint32_t);
struct Slot { uint32_t commit, checksum, words[kWords]; };
struct Journal { Slot slots[2]; };

inline uint32_t clamp(uint64_t n) { return n > UINT32_MAX ? UINT32_MAX : uint32_t(n); }
inline uint32_t hashWords(const uint32_t* words) {
  uint32_t h = 2166136261U;
  for (size_t i = 0; i < kWords; ++i) h = (h ^ words[i]) * 16777619U;
  return h;
}

// Single ISR writer; bounded readers never wait for it. Invalidate before any
// payload store and commit last. The other bank survives a reset mid-write.
inline void publish(Journal& journal, uint32_t sequence, const Snapshot& sample) {
  Slot& slot = journal.slots[sequence & 1U];
  uint32_t words[kWords];
  memcpy(words, &sample, sizeof(words));
  __atomic_store_n(&slot.commit, 0U, __ATOMIC_SEQ_CST);
  for (size_t i = 0; i < kWords; ++i) __atomic_store_n(&slot.words[i], words[i], __ATOMIC_RELAXED);
  __atomic_store_n(&slot.checksum, hashWords(words), __ATOMIC_RELAXED);
  __atomic_store_n(&slot.commit, sequence, __ATOMIC_RELEASE);
}

inline bool readSlot(const Slot& slot, Snapshot& sample, uint32_t& sequence) {
  const uint32_t before = __atomic_load_n(&slot.commit, __ATOMIC_ACQUIRE);
  if (!before) return false;
  uint32_t words[kWords];
  for (size_t i = 0; i < kWords; ++i) words[i] = __atomic_load_n(&slot.words[i], __ATOMIC_RELAXED);
  const uint32_t checksum = __atomic_load_n(&slot.checksum, __ATOMIC_RELAXED);
  __atomic_thread_fence(__ATOMIC_SEQ_CST);
  if (before != __atomic_load_n(&slot.commit, __ATOMIC_ACQUIRE) || words[0] != kSchema ||
      checksum != hashWords(words)) return false;
  memcpy(&sample, words, sizeof(sample));
  sequence = before;
  return true;
}

inline bool read(const Journal& journal, Snapshot& sample) {
  Snapshot a{}, b{};
  uint32_t sa = 0, sb = 0;
  const bool va = readSlot(journal.slots[0], a, sa);
  const bool vb = readSlot(journal.slots[1], b, sb);
  if (!va && !vb) return false;
  sample = vb && (!va || int32_t(sb - sa) > 0) ? b : a;
  return true;
}

class State {
 public:
  void reset(uint32_t firmware, uint32_t core, uint32_t tick_hz) {
    value_ = {};
    value_.schema = kSchema;
    value_.firmware = firmware;
    value_.irq_core = core;
    value_.tick_hz = tick_hz;
    started_ = false;
  }

  const Snapshot& sample(uint64_t hardware, int64_t system, uint32_t t0, uint32_t t1,
                         uint32_t rearm_error) {
    ++value_.samples;
    value_.flags = rearm_error ? RearmFailed : 0U;
    value_.rearm_error = rearm_error;
    const uint32_t ticks[2] = {t0, t1};
    if (started_) {
      const uint64_t dh = hardware - hardware_;
      const bool backwards = system < system_;
      const uint64_t ds = backwards ? 0 : uint64_t(system) - uint64_t(system_);
      value_.delta_hardware_us = clamp(dh);
      value_.delta_system_us = clamp(ds);
      const uint32_t skew = backwards ? UINT32_MAX : clamp(dh > ds ? dh - ds : ds - dh);
      if (backwards) value_.flags |= ClockBackwards;
      if (skew > kSkewUs) value_.flags |= ClockSkew;
      if (dh > kGapUs) value_.flags |= IrqGap;
      if (value_.delta_hardware_us > value_.max_irq_gap_us) value_.max_irq_gap_us = value_.delta_hardware_us;
      if (skew > value_.max_clock_skew_us) value_.max_clock_skew_us = skew;
      for (size_t i = 0; i < 2; ++i) {
        value_.delta_ticks[i] = ticks[i] - value_.ticks[i];
        value_.stalled_us[i] = value_.delta_ticks[i] ? 0 : clamp(uint64_t(value_.stalled_us[i]) + dh);
        if (value_.stalled_us[i] > value_.max_stalled_us[i]) value_.max_stalled_us[i] = value_.stalled_us[i];
        if (value_.stalled_us[i] >= kGapUs) value_.flags |= i == 0 ? Tick0Stalled : Tick1Stalled;
      }
    }
    value_.hardware_lo = uint32_t(hardware);
    value_.hardware_hi = uint32_t(hardware >> 32);
    value_.system_lo = uint32_t(uint64_t(system));
    value_.system_hi = uint32_t(uint64_t(system) >> 32);
    value_.ticks[0] = t0;
    value_.ticks[1] = t1;
    if (value_.flags) {
      ++value_.anomaly_samples;
      value_.sticky_flags |= value_.flags;
      value_.fault_sample = value_.samples;
      value_.fault_hardware_lo = value_.hardware_lo;
      value_.fault_hardware_hi = value_.hardware_hi;
      value_.fault_system_lo = value_.system_lo;
      value_.fault_system_hi = value_.system_hi;
      value_.fault_flags = value_.flags;
    }
    hardware_ = hardware;
    system_ = system;
    started_ = true;
    return value_;
  }

 private:
  Snapshot value_{};
  uint64_t hardware_ = 0;
  int64_t system_ = 0;
  bool started_ = false;
};
} // namespace ofe_p4_timer_diag
