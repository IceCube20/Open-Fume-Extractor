#pragma once

#include <cstdint>
#include <cstring>
#include <driver/uart.h>

// StateGuard serializes the only writer. Copy at most one complete frame into
// a sufficiently empty SDK TX ring, then poll hardware completion without wait.
template<unsigned Capacity> class OfeLocalUartTx {
 public:
  static constexpr unsigned FRAME_SIZE = 196;
  explicit OfeLocalUartTx(uart_port_t port) : port_(port) {}
  bool busy() const { return count_ != 0; }
  bool healthy() const { return healthy_; }
  bool canSubmit() const { return healthy_ && count_ < Capacity; }
  bool submit(const uint8_t* data, unsigned len) {
    if (!data || !len || len > FRAME_SIZE || !canSubmit()) return false;
    Frame& frame = frames_[(head_ + count_) % Capacity];
    std::memcpy(frame.data, data, len); frame.len = uint16_t(len); ++count_;
    return true;
  }
  bool dropWaiting() {
    if (!count_) return false;
    const bool cancelled_head = offset_ == 0;
    count_ = offset_ ? 1 : 0; // Never cut a frame already on the wire.
    if (!count_) { offset_ = 0; started_ = false; }
    return cancelled_head;
  }
  void reset() { head_ = count_ = offset_ = 0; started_ = false; healthy_ = true; }
  bool poll(uint32_t now, uint32_t baud) {
    if (!count_ || !healthy_) return false;
    Frame& frame = frames_[head_];
    if (!started_) { began_ = now; started_ = true; }
    if (offset_ < frame.len) {
      size_t free_bytes = 0;
      if (uart_get_tx_buffer_free_size(port_, &free_bytes) != ESP_OK) { fail(); return false; }
      // Leave room for driver ring-item metadata. No competing writer/config
      // change is allowed between this check and the bounded copy.
      if (free_bytes >= unsigned(frame.len) + 64U) {
        const int n = uart_write_bytes(port_, frame.data, frame.len);
        if (n != frame.len) { fail(); return false; }
        offset_ = frame.len;
      }
    }
    if (offset_ == frame.len) {
      const auto result = uart_wait_tx_done(port_, 0);
      if (result == ESP_OK) {
        head_ = (head_ + 1) % Capacity; --count_; offset_ = 0; started_ = false;
        return true;
      }
      if (result != ESP_ERR_TIMEOUT) { fail(); return false; }
    }
    const uint32_t safe_baud = baud >= 300 ? baud : 300;
    const uint32_t deadline = (uint32_t(frame.len) * 12000U + safe_baud - 1U) / safe_baud + 250U;
    if (uint32_t(now - began_) > deadline) fail();
    return false;
  }
 private:
  void fail() { healthy_ = false; count_ = offset_ = 0; started_ = false; }
  struct Frame { uint16_t len; uint8_t data[FRAME_SIZE]; };
  static_assert(Capacity > 0, "UART queue requires a slot");
  Frame frames_[Capacity]{};
  uart_port_t port_;
  unsigned head_ = 0, count_ = 0, offset_ = 0;
  bool started_ = false, healthy_ = true;
  uint32_t began_ = 0;
};
