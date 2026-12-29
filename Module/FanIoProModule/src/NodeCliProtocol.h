#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

namespace ofe_node_cli {
constexpr uint8_t Command = 0x62, Version = 1;
constexpr size_t MaxCommand = 63, MaxOutput = 1024, Header = 10, TextPerPage = 182;
constexpr size_t MaxMcuOutput = 8192;
constexpr uint32_t SessionMs = 10000;
enum Error : uint8_t { Ok, Unsupported, Offline, Busy, Timeout, Invalid, Stale };
struct Page {
  Error error = Invalid;
  uint16_t total = 0, count = 0;
  char text[TextPerPage + 1] = {};
};
inline uint16_t u16(const uint8_t* p) { return uint16_t(p[0]) | uint16_t(p[1]) << 8; }
inline uint32_t u32(const uint8_t* p) { return uint32_t(u16(p)) | uint32_t(u16(p + 2)) << 16; }
inline void put16(uint8_t* p, uint16_t v) { p[0] = uint8_t(v); p[1] = uint8_t(v >> 8); }
inline void put32(uint8_t* p, uint32_t v) { put16(p, uint16_t(v)); put16(p + 2, uint16_t(v >> 16)); }
inline bool normalize(const char* input, char (&out)[MaxCommand + 1]) {
  if (!input) return false;
  size_t n = 0;
  while (*input == ' ' || *input == '\t') ++input;
  while (*input) {
    const uint8_t c = uint8_t(*input++);
    if (n == MaxCommand || c < 32 || c > 126) return false;
    out[n++] = c >= 'A' && c <= 'Z' ? char(c + 32) : char(c);
  }
  while (n && out[n - 1] == ' ') --n;
  out[n] = 0;
  return n != 0;
}
inline bool parseUnsigned(const char* input, uint32_t maximum, uint32_t& value, unsigned base = 10) {
  if (!input || !*input) return false;
  if (base == 0) { base = 10; if (input[0] == '0' && (input[1] == 'x' || input[1] == 'X')) { base = 16; input += 2; } }
  if (!*input) return false;
  uint32_t n = 0;
  while (*input) {
    const unsigned char c = *input++;
    const unsigned d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 255;
    if (d >= base || d > maximum || n > (maximum - d) / base) return false;
    n = n * base + d;
  }
  value = n;
  return true;
}
class Text {
 public:
  Text(char* out, size_t capacity) : out_(out), capacity_(capacity) { if (capacity_) out_[0] = 0; }
  void add(const char* format, ...) {
    if (used_ + 1 >= capacity_) return;
    va_list args; va_start(args, format);
    const int n = vsnprintf(out_ + used_, capacity_ - used_, format, args);
    va_end(args);
    if (n < 0) return;
    used_ += size_t(n) < capacity_ - used_ ? size_t(n) : capacity_ - used_ - 1;
  }
 private:
  char* out_; size_t capacity_, used_ = 0;
};
using Executor = void (*)(const char*, char*, size_t);

// Largest complete UTF-8 prefix within a byte budget. Used only for locally
// rendered MCU text; commands and Fan/IO bus replies remain ASCII.
inline size_t utf8Prefix(const char* text, size_t length) {
  if (!length) return 0;
  size_t start = length - 1;
  while (start && (uint8_t(text[start]) & 0xC0U) == 0x80U) --start;
  const uint8_t lead = uint8_t(text[start]);
  const size_t width = lead < 0x80 ? 1 : (lead & 0xE0) == 0xC0 ? 2 : (lead & 0xF0) == 0xE0 ? 3 : (lead & 0xF8) == 0xF0 ? 4 : 1;
  return length - start < width ? start : length;
}

// One bounded snapshot. Repeated first pages with the same id do not execute
// twice, including a confirmed reboot. Continuations never execute a command.
template<size_t Capacity = MaxOutput, bool Utf8 = false>
class BasicSession {
  static_assert(Capacity > 1 && Capacity <= UINT16_MAX, "CLI reply capacity must fit the wire length");
 public:
  uint8_t handle(const uint8_t* request, size_t length, uint32_t now, bool busy,
                 Executor execute, uint8_t* response) {
    if (!request || length < 7 || length > 7 + MaxCommand || request[0] != Version) return fail(response, 2);
    const uint32_t id = u32(request + 1);
    const uint16_t offset = u16(request + 5);
    if (!id) return fail(response, 3);
    if (busy) return fail(response, 4);
    const bool live = valid_ && uint32_t(now - started_) < SessionMs;
    if (offset == 0) {
      if (length == 7) return fail(response, 2);
      char raw[MaxCommand + 1] = {}, command[MaxCommand + 1] = {};
      memcpy(raw, request + 7, length - 7);
      // Embedded NUL must not hide a second command or unvalidated bytes.
      if (memchr(raw, 0, length - 7) || !normalize(raw, command)) return fail(response, 3);
      if (live && id == id_) {
        if (strcmp(command, command_)) return fail(response, 3);
      } else {
        if (live && !finished_) return fail(response, 4);
        if (valid_ && id == id_) return fail(response, 3); // expired ids cannot replay a side effect
        id_ = id; started_ = now; valid_ = true; finished_ = false;
        memcpy(command_, command, strlen(command) + 1);
        output_[0] = 0;
        execute(command_, output_, sizeof(output_));
        output_[Capacity - 1] = 0;
        total_ = uint16_t(strlen(output_));
      }
    } else if (length != 7 || !live || id != id_) return fail(response, 3);
    if (offset > total_) return fail(response, 3);
    size_t count = total_ - offset < TextPerPage ? total_ - offset : TextPerPage;
    if (Utf8) count = utf8Prefix(output_ + offset, count);
    response[0] = 0; response[1] = Version;
    put32(response + 2, id_); put16(response + 6, offset); put16(response + 8, total_);
    memcpy(response + Header, output_ + offset, count);
    if (offset + count >= total_) finished_ = true;
    return uint8_t(Header + count);
  }
 private:
  static uint8_t fail(uint8_t* response, uint8_t status) { response[0] = status; return 1; }
  uint32_t id_ = 0, started_ = 0;
  uint16_t total_ = 0;
  bool valid_ = false, finished_ = false;
  char command_[MaxCommand + 1] = {}, output_[Capacity] = {};
};
using Session = BasicSession<>;

inline bool decode(const uint8_t* p, size_t n, uint32_t id, uint16_t offset, Page& page,
                   size_t max_output = MaxOutput, bool ascii = true) {
  page = {};
  if (!p || !n) return false;
  if (p[0] != 0) {
    if (n != 1) return false;
    page.error = p[0] == 1 || p[0] == 6 ? Unsupported : p[0] == 4 ? Busy : Stale;
    return true;
  }
  if (n < Header || n > Header + TextPerPage || p[1] != Version || u32(p + 2) != id || u16(p + 6) != offset) return false;
  const uint16_t total = u16(p + 8), count = uint16_t(n - Header);
  if (total >= max_output || offset > total || count > total - offset || (!count && offset < total)) return false;
  for (size_t i = Header; i < n; ++i) if ((p[i] < 32 && p[i] != '\n' && p[i] != '\r' && p[i] != '\t') || p[i] == 127 || (ascii && p[i] > 126)) return false;
  page.total = total; page.count = count; page.error = Ok;
  memcpy(page.text, p + Header, count); page.text[count] = 0;
  return true;
}
inline const char* errorName(Error error) {
  switch (error) {
    case Ok: return "OK"; case Unsupported: return "UNSUPPORTED"; case Offline: return "OFFLINE";
    case Busy: return "BUSY"; case Timeout: return "TIMEOUT"; case Stale: return "STALE";
    default: return "INVALID";
  }
}
} // namespace ofe_node_cli
