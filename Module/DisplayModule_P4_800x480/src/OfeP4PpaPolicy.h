#pragma once
#include <stdint.h>
#include <string.h>

namespace ofe_p4_ppa_policy {
enum class Mode : uint8_t { Off, Fill, Image };
// The previous selector chose software for clipped fills <= 65536 pixels.
// A minimum of 65537 preserves that exact boundary.
constexpr uint32_t referenceMinimum = 65537U;
constexpr uint32_t maxMinimum = 384001U;
struct Policy { Mode mode; uint32_t minimum; };
inline Policy defaults(bool image) { return {image ? Mode::Image : Mode::Fill, referenceMinimum}; }
inline const char* name(Mode mode) {
  switch (mode) { case Mode::Off: return "off"; case Mode::Fill: return "fill"; case Mode::Image: return "image"; }
  return "unknown";
}
inline bool supported(const Policy& p, bool image) {
  return p.minimum >= 1 && p.minimum <= maxMinimum &&
    (p.mode == Mode::Off || p.mode == Mode::Fill || (image && p.mode == Mode::Image));
}
// Returns false for empty, invalid or unsupported requests, without mutating output.
inline bool parse(const char* arg, Policy current, bool image, Policy& output) {
  if (!arg) return false;
  while (*arg == ' ' || *arg == '\t') ++arg;
  if (!strcmp(arg, "off")) current.mode = Mode::Off;
  else if (!strcmp(arg, "fill")) current.mode = Mode::Fill;
  else if (!strcmp(arg, "image")) current.mode = Mode::Image;
  else if (!strcmp(arg, "reset")) current = defaults(image);
  else if (!strncmp(arg, "threshold", 9) && (arg[9] == ' ' || arg[9] == '\t')) {
    arg += 9;
    while (*arg == ' ' || *arg == '\t') ++arg;
    if (!*arg) return false;
    uint32_t value = 0;
    for (; *arg; ++arg) {
      if (*arg < '0' || *arg > '9') return false;
      const uint32_t digit = static_cast<uint32_t>(*arg - '0');
      if (value > (maxMinimum - digit) / 10U) return false;
      value = value * 10U + digit;
    }
    current.minimum = value;
  } else return false;
  if (!supported(current, image)) return false;
  output = current;
  return true;
}
}
