#pragma once

#include <stdint.h>
#include "Rs485PeripheralBus.h"

namespace ofe_discovery {

inline uint32_t responseDelayMs(uint32_t mixed_uid, const jbc_rs485::Frame& request) {
  if (request.len == 2 && request.payload[1] == jbc_rs485::UID_DISCOVERY_JOIN_WINDOW_MS)
    return 5UL + (mixed_uid & 0x0FUL) * 3UL;
  return 5UL + (mixed_uid & 0x3FUL) * 6UL;
}

inline bool responseExpired(uint32_t now_ms, uint32_t scheduled_ms) {
  return uint32_t(now_ms - scheduled_ms) > jbc_rs485::UID_DISCOVERY_REPLY_LIFETIME_MS;
}

} // namespace ofe_discovery

