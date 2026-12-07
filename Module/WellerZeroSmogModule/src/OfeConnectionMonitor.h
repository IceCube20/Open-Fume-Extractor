#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace ofe_connection {
constexpr uint8_t FIRST_ADDRESS = 0x10, ADDRESS_COUNT = 96, MAP_BYTES = ADDRESS_COUNT / 8;
constexpr size_t SYNC_BYTES = 8 + MAP_BYTES * 2;
constexpr uint32_t POLICY_TIMEOUT_MS = 8000;
inline bool validAddress(uint8_t addr) { return addr >= FIRST_ADDRESS && addr - FIRST_ADDRESS < ADDRESS_COUNT; }
inline void initialize(uint8_t (&payload)[SYNC_BYTES]) {
  memset(payload + 6, 0, SYNC_BYTES - 6); payload[6] = 0xC7; payload[7] = 1;
}
inline void set(uint8_t (&payload)[SYNC_BYTES], uint8_t addr, bool muted, bool required) {
  if (!validAddress(addr)) return;
  const uint8_t bit = addr - FIRST_ADDRESS, mask = uint8_t(1U << (bit % 8));
  auto& mute = payload[8 + bit / 8]; auto& need = payload[8 + MAP_BYTES + bit / 8];
  mute = (mute & uint8_t(~mask)) | (muted ? mask : 0);
  need = (need & uint8_t(~mask)) | (required ? mask : 0);
}
class Policy {
public:
  void sync(const uint8_t* payload, size_t size, uint8_t address, uint32_t now) {
    valid_ = false; muted_ = required_ = false;
    if (!payload || size != SYNC_BYTES || payload[6] != 0xC7 || payload[7] != 1 || !validAddress(address)) return;
    const uint8_t bit = address - FIRST_ADDRESS, mask = uint8_t(1U << (bit % 8));
    muted_ = payload[8 + bit / 8] & mask;
    required_ = payload[8 + MAP_BYTES + bit / 8] & mask;
    received_ = now; valid_ = true;
  }
  bool required(uint32_t now) const { return fresh(now) && required_; }
  bool enabled(uint32_t now) const { return !fresh(now) || !muted_ || required_; }
private:
  bool fresh(uint32_t now) const { return valid_ && uint32_t(now - received_) <= POLICY_TIMEOUT_MS; }
  uint32_t received_ = 0;
  bool valid_ = false, muted_ = false, required_ = false;
};
} // namespace ofe_connection
