#pragma once

#include <stddef.h>
#include <stdint.h>
#include <atomic>

namespace ofe_locate {
constexpr uint8_t FIRST_ADDRESS = 0x10;
constexpr uint8_t ADDRESS_COUNT = 96;
constexpr size_t SYNC_BYTES = 14;
constexpr uint32_t LEASE_MS = 8000;

inline void initialize(uint8_t (&payload)[SYNC_BYTES]) {
  payload[0] = 0xC8;
  payload[1] = 1;
  for (size_t i = 2; i < SYNC_BYTES; ++i) payload[i] = 0;
}

inline void set(uint8_t (&payload)[SYNC_BYTES], uint8_t address) {
  if (address < FIRST_ADDRESS || address - FIRST_ADDRESS >= ADDRESS_COUNT) return;
  const uint8_t bit = address - FIRST_ADDRESS;
  payload[2 + bit / 8] |= uint8_t(1U << (bit % 8));
}

class Lease {
public:
  bool sync(const uint8_t* payload, size_t size, uint8_t address, uint32_t now) {
    if (!payload || size != SYNC_BYTES || payload[0] != 0xC8 || payload[1] != 1 ||
        address < FIRST_ADDRESS || address - FIRST_ADDRESS >= ADDRESS_COUNT) return false;
    const uint8_t bit = address - FIRST_ADDRESS;
    const bool active = (payload[2 + bit / 8] & uint8_t(1U << (bit % 8))) != 0;
    const uint32_t deadline = now + LEASE_MS;
    expires_ms_.store(active ? (deadline ? deadline : 1U) : 0U);
    return true;
  }

  bool active(uint32_t now) const {
    uint32_t deadline = expires_ms_.load();
    if (!deadline) return false;
    if (int32_t(deadline - now) > 0) return true;
    expires_ms_.compare_exchange_strong(deadline, 0U);
    return false;
  }

private:
  // Bus reception and LED/UI loops may run on different cores.
  mutable std::atomic<uint32_t> expires_ms_{0};
};
}
