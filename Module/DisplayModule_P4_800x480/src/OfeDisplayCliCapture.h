#pragma once
#include "NodeCliProtocol.h"
#include <atomic>

// Only the executing loop task is captured; concurrent GUI/bus logs stay local.
class OfeDisplayCliCapture {
 public:
  void begin(char* text, size_t capacity) {
    text_ = text; capacity_ = capacity; used_ = 0; truncated_ = false;
    if (capacity_) text_[0] = 0;
    owner_.store(xTaskGetCurrentTaskHandle(), std::memory_order_release);
  }
  bool active() const {
    return owner_.load(std::memory_order_acquire) == xTaskGetCurrentTaskHandle();
  }
  bool write(const char* text, bool newline = false) {
    if (!active()) return false;
    append(text ? text : "");
    if (newline) append("\n");
    return true;
  }
  void finish() {
    owner_.store(nullptr, std::memory_order_release);
    static const char marker[] = "\n[Output truncated]\n";
    if (!capacity_) return;
    if (truncated_ && capacity_ >= sizeof(marker)) {
      if (used_ > capacity_ - sizeof(marker)) used_ = capacity_ - sizeof(marker);
      used_ = ofe_node_cli::utf8Prefix(text_, used_);
      memcpy(text_ + used_, marker, sizeof(marker));
    } else {
      used_ = ofe_node_cli::utf8Prefix(text_, used_);
      text_[used_] = 0;
    }
  }
 private:
  void append(const char* text) {
    const size_t length = strlen(text);
    const size_t available = capacity_ && used_ < capacity_ - 1 ? capacity_ - 1 - used_ : 0;
    const size_t count = length < available ? length : available;
    if (count) { memcpy(text_ + used_, text, count); used_ += count; text_[used_] = 0; }
    if (count != length) truncated_ = true;
  }
  std::atomic<TaskHandle_t> owner_{nullptr};
  char* text_ = nullptr;
  size_t capacity_ = 0, used_ = 0;
  bool truncated_ = false;
};
