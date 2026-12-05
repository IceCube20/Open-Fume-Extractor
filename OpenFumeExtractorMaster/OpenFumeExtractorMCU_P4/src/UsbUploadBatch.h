#pragma once
#include "UsbStoragePolicy.h"

namespace ofe_usb {
// Aggregate parser fragments without buffering an entire HTTP request or file.
class UploadBatch {
 public:
  bool begin(uint8_t* scratch, size_t capacity, uint32_t token, size_t offset) {
    scratch_ = scratch; token_ = token; offset_ = offset;
    accepted_ = written_ = buffered_ = 0; ended_ = false;
    ok_ = scratch && capacity >= TRANSFER_CHUNK_BYTES && token && offset <= MAX_FILE_BYTES;
    return ok_;
  }
  template<class Sink> bool append(const uint8_t* data, size_t bytes, Sink sink) {
    if (!ok_) return false;
    if (ended_) { abort(); return false; }
    if ((!data && bytes) || bytes > HTTP_UPLOAD_CHUNK_BYTES - accepted_ ||
        bytes > MAX_FILE_BYTES - offset_ - accepted_) { abort(); return false; }
    while (bytes) {
      const size_t space = TRANSFER_CHUNK_BYTES - buffered_;
      const size_t count = bytes < space ? bytes : space;
      memcpy(scratch_ + buffered_, data, count);
      accepted_ += count; buffered_ += count; data += count; bytes -= count;
      if (buffered_ == TRANSFER_CHUNK_BYTES && !flush(sink)) return false;
    }
    return true;
  }
  template<class Sink> bool finish(Sink sink) {
    if (!ok_ || ended_ || !accepted_) { abort(); return false; }
    ended_ = true;
    return flush(sink);
  }
  void abort() { ok_ = false; buffered_ = 0; }
  bool complete() const { return ok_ && ended_ && accepted_ && written_ == accepted_; }
 private:
  template<class Sink> bool flush(Sink sink) {
    if (!buffered_) return true;
    if (!sink(token_, offset_ + written_, scratch_, buffered_)) { abort(); return false; }
    written_ += buffered_; buffered_ = 0;
    return true;
  }
  uint8_t* scratch_ = nullptr;
  uint32_t token_ = 0;
  size_t offset_ = 0, accepted_ = 0, written_ = 0, buffered_ = 0;
  bool ok_ = false, ended_ = false;
};
}  // namespace ofe_usb
