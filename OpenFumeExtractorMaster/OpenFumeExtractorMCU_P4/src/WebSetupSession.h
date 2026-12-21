#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace ofe_web_security {
constexpr uint32_t SETUP_SESSION_MS = 600000;
constexpr char SETUP_COOKIE_NAME[] = "ofe_setup";

// RAM-only, fixed lifetime, one setup client. Never authenticates normal LAN APIs.
class SetupSession {
public:
  void clear() { memset(token_, 0, sizeof(token_)); peer_ = issued_ = 0; }
  void begin(const char* token, uint32_t peer, uint32_t now) {
    clear();
    if (!token || strlen(token) != 32 || !peer) return;
    for (size_t i = 0; i < 32; ++i)
      if (!((token[i] >= '0' && token[i] <= '9') || (token[i] >= 'a' && token[i] <= 'f'))) return;
    memcpy(token_, token, 32); peer_ = peer; issued_ = now;
  }
  bool accepts(const char* cookies, size_t length, uint32_t peer, uint32_t now) const {
    if (!token_[0] || peer != peer_ || uint32_t(now - issued_) >= SETUP_SESSION_MS || !cookies) return false;
    const char* found = nullptr;
    for (size_t start = 0; start < length;) {
      size_t end = start;
      while (end < length && cookies[end] != ';') ++end;
      size_t first = start, last = end;
      while (first < last && (cookies[first] == ' ' || cookies[first] == '\t')) ++first;
      while (last > first && (cookies[last-1] == ' ' || cookies[last-1] == '\t')) --last;
      constexpr size_t name_size = sizeof(SETUP_COOKIE_NAME)-1;
      if (last-first >= name_size+1 && !memcmp(cookies+first, SETUP_COOKIE_NAME, name_size) && cookies[first+name_size] == '=') {
        if (found || last-first != name_size+1+32) return false;
        found = cookies+first+name_size+1;
      }
      start = end+1;
    }
    if (!found) return false;
    uint8_t different = 0;
    for (size_t i = 0; i < 32; ++i) different |= uint8_t(found[i] ^ token_[i]);
    return different == 0;
  }
private:
  char token_[33] = {};
  uint32_t peer_ = 0, issued_ = 0;
};
}
