#pragma once
#include "NodeCliProtocol.h"
#include <atomic>

namespace ofe_display_cli {
constexpr size_t Capacity = 8192;

// Transport owns request metadata; the loop owns the output while Running.
// Release/acquire publishes each immutable command/result without a GUI lock.
class RemoteSession {
 public:
  enum class Phase : uint8_t { Idle, Queued, Running, Ready, Drained };
  uint8_t handle(const uint8_t* request, size_t length, uint32_t now, bool busy, uint8_t* response) {
    using namespace ofe_node_cli;
    if (!request || length < 7 || length > 7 + MaxCommand || request[0] != Version) return fail(response, 2);
    const uint32_t id = u32(request + 1);
    const uint16_t offset = u16(request + 5);
    if (!id || offset >= Capacity) return fail(response, 3);
    if (busy) return fail(response, 4);
    const Phase phase = phase_.load(std::memory_order_acquire);
    if (phase == Phase::Queued || phase == Phase::Running) return fail(response, 4);
    const bool live = phase != Phase::Idle && uint32_t(now - completed_ms_) < SessionMs;
    if (!offset) {
      char raw[MaxCommand + 1] = {}, command[MaxCommand + 1] = {};
      if (length == 7 || memchr(request + 7, 0, length - 7)) return fail(response, 3);
      memcpy(raw, request + 7, length - 7);
      if (!normalize(raw, command)) return fail(response, 3);
      if (phase != Phase::Idle && id == id_) {
        if (!live || strcmp(command, command_)) return fail(response, 3);
      } else {
        if (phase == Phase::Ready && live) return fail(response, 4);
        id_ = id;
        memcpy(command_, command, strlen(command) + 1);
        phase_.store(Phase::Queued, std::memory_order_release);
        return fail(response, 4);
      }
    } else if (length != 7 || !live || id != id_) return fail(response, 3);
    if (offset > total_) return fail(response, 3);
    const size_t remaining = total_ - offset;
    const size_t count = utf8Prefix(output_ + offset, remaining < TextPerPage ? remaining : TextPerPage);
    response[0] = 0; response[1] = Version;
    put32(response + 2, id_); put16(response + 6, offset); put16(response + 8, total_);
    memcpy(response + Header, output_ + offset, count);
    if (offset + count >= total_) phase_.store(Phase::Drained, std::memory_order_release);
    return uint8_t(Header + count);
  }
  bool begin() {
    // Single loop consumer; the transport cannot replace a queued/running job.
    if (phase_.load(std::memory_order_acquire) != Phase::Queued) return false;
    phase_.store(Phase::Running, std::memory_order_release);
    return true;
  }
  const char* command() const { return command_; }
  char* output() { return output_; }
  void finish(uint32_t now) {
    output_[Capacity - 1] = 0;
    total_ = uint16_t(strlen(output_));
    completed_ms_ = now;
    phase_.store(Phase::Ready, std::memory_order_release);
  }
  bool deliveredOrExpired(uint32_t now) const {
    const Phase phase = phase_.load(std::memory_order_acquire);
    return phase == Phase::Drained || (phase == Phase::Ready && uint32_t(now - completed_ms_) >= ofe_node_cli::SessionMs);
  }
 private:
  static uint8_t fail(uint8_t* response, uint8_t status_code) { response[0] = status_code; return 1; }
  std::atomic<Phase> phase_{Phase::Idle};
  uint32_t id_ = 0, completed_ms_ = 0;
  uint16_t total_ = 0;
  char command_[ofe_node_cli::MaxCommand + 1] = {}, output_[Capacity] = {};
};
} // namespace ofe_display_cli
