#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace ofe_fanio {
// A complete 8 MHz SPI/DMA waveform, including low reset guards on both ends.
static const size_t LED_RESET_BYTES = 400;
inline size_t ledWireBytes(size_t bytes) { return (bytes*10+2*LED_RESET_BYTES+3)&~size_t(3); }
inline bool ledEncodeWire(const uint8_t* frame, size_t bytes, bool rgbw, uint8_t* wire, size_t capacity) {
  if (!frame || !wire || capacity < ledWireBytes(bytes)) return false;
  memset(wire,0,capacity);
  size_t output = LED_RESET_BYTES;
  uint32_t pending = 0;
  uint8_t bits = 0;
  // 1.25 us per LED bit. WS2812: 0.375/0.750 us high; SK6812: 0.250/0.625 us high.
  const uint16_t zero = rgbw ? 0x300 : 0x380;
  const uint16_t one = rgbw ? 0x3E0 : 0x3F0;
  for (size_t i=0; i<bytes; ++i) {
    for (uint8_t mask=0x80; mask; mask>>=1) {
      pending = (pending<<10) | ((frame[i]&mask) ? one : zero);
      bits += 10;
      while (bits >= 8) { bits -= 8; wire[output++] = uint8_t(pending>>bits); }
    }
  }
  return true;
}
}
