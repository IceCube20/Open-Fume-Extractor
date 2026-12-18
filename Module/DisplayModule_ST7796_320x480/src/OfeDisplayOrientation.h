#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>

class OfeDisplayOrientation {
 public:
  static bool valid(uint8_t degrees) { return degrees == 0 || degrees == 180; }
  void begin(uint8_t degrees) {
    if (!valid(degrees)) degrees = 0;
    active_.store(degrees); selected_.store(degrees); phase_.store(Idle);
  }
  uint8_t active() const { return active_.load(std::memory_order_relaxed); }
  uint8_t selected() const { return selected_.load(std::memory_order_relaxed); }
  bool pending() const { return phase_.load(std::memory_order_acquire) != Idle; }
  bool request(uint8_t degrees, bool (*save)(uint8_t)) {
    if (!valid(degrees) || !save) return false;
    const uint8_t phase = phase_.load(std::memory_order_acquire);
    if ((phase == Ready || phase == Applying) && degrees == selected()) return true;
    uint8_t expected = Idle;
    if (!phase_.compare_exchange_strong(expected, Saving, std::memory_order_acq_rel)) return false;
    if (degrees == active()) { phase_.store(Idle, std::memory_order_release); return true; }
    if (!save(degrees)) { phase_.store(Idle, std::memory_order_release); return false; }
    selected_.store(degrees, std::memory_order_relaxed);
    phase_.store(Ready, std::memory_order_release);
    return true;
  }
  bool take(uint8_t& degrees) {
    uint8_t expected = Ready;
    if (!phase_.compare_exchange_strong(expected, Applying, std::memory_order_acq_rel)) return false;
    degrees = selected();
    return true;
  }
  // GUI task only, after old transfers have drained and before the full redraw.
  void activate(uint8_t degrees) { active_.store(degrees, std::memory_order_relaxed); }
  void finish() { phase_.store(Idle, std::memory_order_release); }
  static void reverse(uint16_t* pixels, size_t count) {
    if (!pixels) return;
    for (size_t i = 0; i < count / 2; ++i) {
      const uint16_t value = pixels[i];
      pixels[i] = pixels[count - i - 1]; pixels[count - i - 1] = value;
    }
  }
 private:
  enum : uint8_t { Idle, Saving, Ready, Applying };
  std::atomic<uint8_t> active_{0}, selected_{0}, phase_{Idle};
};
