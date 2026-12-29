#pragma once
#include <Print.h>
#include "NodeCliProtocol.h"

// The same formatters write to Serial or to this bounded in-memory Print sink.
// It consumes excess bytes without retry loops and explicitly marks truncation.
class BoundedCliPrint : public Print {
 public:
  BoundedCliPrint(char* text, size_t capacity) : text_(text), capacity_(capacity) { if (capacity_) text_[0] = 0; }
  using Print::write;
  size_t write(uint8_t value) override { return write(&value, 1); }
  size_t write(const uint8_t* bytes, size_t length) override {
    const size_t available = capacity_ && used_ < capacity_ - 1 ? capacity_ - 1 - used_ : 0;
    const size_t count = length < available ? length : available;
    if (count) { memcpy(text_ + used_, bytes, count); used_ += count; text_[used_] = 0; }
    if (count != length) truncated_ = true;
    return length;
  }
  void finish() {
    if (!capacity_) return;
    static const char marker[] = "\n[Output truncated]\n";
    if (truncated_ && capacity_ - 1 >= sizeof(marker) - 1) {
      const size_t prefix = capacity_ - sizeof(marker);
      if (used_ > prefix) used_ = prefix;
      used_ = ofe_node_cli::utf8Prefix(text_, used_);
      memcpy(text_ + used_, marker, sizeof(marker)); used_ += sizeof(marker) - 1;
    } else { used_ = ofe_node_cli::utf8Prefix(text_, used_); text_[used_] = 0; }
  }
 private:
  char* text_; size_t capacity_, used_ = 0;
  bool truncated_ = false;
};
