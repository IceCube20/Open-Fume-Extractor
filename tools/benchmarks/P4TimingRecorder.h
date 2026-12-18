#pragma once
#include <stdint.h>

namespace ofe_p4_timing {
enum class Kind : uint8_t {
  Handler, Flush, Fill, Label, Letter, Border, Shadow, Image, Layer,
  Arc, Line, Triangle, Mask, Blur, PpaFill, PpaBlend, Count
};
struct Sample {
  uint64_t inclusive_us = 0;
  uint64_t exclusive_us = 0;
  uint32_t calls = 0;
  uint32_t max_us = 0;
};

// Single GUI task only. Inclusive wall times include preemption and interrupts.
template <class Clock> class Recorder {
 public:
  static constexpr uint8_t max_depth = 16;
  class Scope {
   public:
    Scope(Recorder& recorder, Kind kind, bool allowed = true) : recorder_(recorder) {
      if (!allowed || !recorder_.active_) return;
      if (!recorder_.depth_ && kind != Kind::Handler) {
        ++recorder_.outside_calls_;
        return;
      }
      if (recorder_.depth_ && kind == Kind::Handler) {
        recorder_.invalidate();
        return;
      }
      if (recorder_.depth_ == max_depth) {
        recorder_.invalidate();
        return;
      }
      generation_ = recorder_.generation_;
      level_ = recorder_.depth_++;
      recorder_.stack_[level_] = {kind, Clock::now(), 0};
      recorded_ = true;
    }
    ~Scope() {
      if (!recorded_ || generation_ != recorder_.generation_) return;
      if (recorder_.depth_ != level_ + 1U) {
        recorder_.invalidate();
        return;
      }
      const auto frame = recorder_.stack_[level_];
      const uint32_t elapsed = Clock::now() - frame.start;
      if (frame.children > elapsed) {
        recorder_.invalidate();
        return;
      }
      auto& sample = recorder_.samples_[static_cast<uint8_t>(frame.kind)];
      ++sample.calls;
      sample.inclusive_us += elapsed;
      sample.exclusive_us += elapsed - frame.children;
      if (elapsed > sample.max_us) sample.max_us = elapsed;
      --recorder_.depth_;
      if (recorder_.depth_) recorder_.stack_[recorder_.depth_ - 1].children += elapsed;
    }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
   private:
    Recorder& recorder_;
    uint32_t generation_ = 0;
    uint8_t level_ = 0;
    bool recorded_ = false;
  };

  void begin(bool enabled) {
    stop();
    for (auto& sample : samples_) sample = Sample();
    valid_ = true;
    outside_calls_ = 0;
    active_ = enabled;
  }
  void stop() {
    if (depth_) valid_ = false;
    active_ = false;
    depth_ = 0;
    ++generation_;
  }
  void clear() { begin(false); }
  bool active() const { return active_; }
  bool valid() const { return valid_; }
  uint32_t outsideCalls() const { return outside_calls_; }
  const Sample& sample(Kind kind) const { return samples_[static_cast<uint8_t>(kind)]; }
  static const char* name(Kind kind) {
    static const char* const names[] = {"handler", "flush", "fill", "label", "letter", "border",
      "shadow", "image", "layer", "arc", "line", "triangle", "mask", "blur", "PPA-fill", "PPA-blend"};
    return names[static_cast<uint8_t>(kind)];
  }
 private:
  struct Frame { Kind kind; uint32_t start; uint64_t children; };
  Sample samples_[static_cast<uint8_t>(Kind::Count)] = {};
  Frame stack_[max_depth] = {};
  uint32_t generation_ = 0;
  uint32_t outside_calls_ = 0;
  uint8_t depth_ = 0;
  bool active_ = false;
  bool valid_ = true;
  void invalidate() { stop(); valid_ = false; }
};
}  // namespace ofe_p4_timing
