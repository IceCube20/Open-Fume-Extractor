#pragma once
#include "Rs485PeripheralBus.h"

namespace ofe_wifi {
class ReplyRetry {
 public:
  static constexpr uint32_t DELAY_MS = 4, TTL_MS = 100;
  static constexpr uint8_t MAX_RETRIES = 3;
  bool pending() const { return pending_; }
  void reset() { pending_ = false; }
  void stage(const jbc_rs485::Frame& frame, uint32_t now_ms) {
    if (pending_) return;
    frame_ = frame; started_ = last_ = now_ms; attempts_ = 0; pending_ = true;
  }
  bool expired(uint32_t now_ms) const { return uint32_t(now_ms - started_) >= TTL_MS; }
  bool due(uint32_t now_ms) const { return pending_ && uint32_t(now_ms - last_) >= DELAY_MS; }
  const jbc_rs485::Frame& frame() const { return frame_; }
  void attempted(uint32_t now_ms, bool sent) {
    last_ = now_ms;
    if (sent || ++attempts_ >= MAX_RETRIES) pending_ = false;
  }
 private:
  jbc_rs485::Frame frame_;
  uint32_t started_ = 0, last_ = 0;
  uint8_t attempts_ = 0;
  bool pending_ = false;
};
} // namespace ofe_wifi
