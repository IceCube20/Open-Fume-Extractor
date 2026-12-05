#pragma once
#include <stddef.h>
#include <string.h>

namespace ofe_web_security {
// Origin and Referer may be absent for authenticated non-browser clients.
inline bool sameOrigin(const char* value, size_t length, const char* host, size_t host_length) {
  if (!length) return true;
  if (!value || !host || !host_length) return false;
  size_t prefix = 0;
  if (length >= 7 && memcmp(value, "http://", 7) == 0) prefix = 7;
  else if (length >= 8 && memcmp(value, "https://", 8) == 0) prefix = 8;
  else return false;
  if (host_length > length - prefix) return false;
  if (memcmp(value + prefix, host, host_length) != 0) return false;
  const size_t end = prefix + host_length;
  return end == length || value[end] == '/';
}
}
