#pragma once
#include <stddef.h>
#include <stdint.h>

namespace ofe_web_tls {
constexpr int Again = -2;
// A TLS write that returns WANT_READ/WRITE must be retried with the same
// buffer and length. Pending data is never overwritten or sent twice.
template <size_t Capacity = 2048> struct Pipe {
  uint8_t bytes[Capacity] = {};
  size_t offset = 0, length = 0;
  template <typename Read, typename Write>
  bool pump(Read read, Write write, bool& progress) {
    if (offset == length) {
      const int n = read(bytes, Capacity);
      if (n == Again) return true;
      if (n <= 0 || size_t(n) > Capacity) return false;
      offset = 0; length = size_t(n); progress = true;
    }
    const int n = write(bytes + offset, length - offset);
    if (n == Again) return true;
    if (n <= 0 || size_t(n) > length - offset) return false;
    offset += size_t(n); progress = true;
    return true;
  }
};
inline bool expired(uint32_t now, uint32_t since, uint32_t timeout) {
  return uint32_t(now - since) >= timeout;
}
}
