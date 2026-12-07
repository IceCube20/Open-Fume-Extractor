#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace ofe_audio {
constexpr uint32_t CLIP_RATE = 16000, CLIP_SECONDS = 10, CLIP_SLOTS = 4;
constexpr size_t WAVE_HEADER_BYTES = 44, MAX_CLIP_BYTES = WAVE_HEADER_BYTES + CLIP_RATE * CLIP_SECONDS * 2;
inline uint32_t wave32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
inline uint16_t wave16(const uint8_t* p) { return uint16_t(p[0]) | uint16_t(p[1]) << 8; }
// Imports are normalized by the browser. Reject every other container/layout,
// including truncated/oversized chunks, instead of trusting an extension.
inline bool canonicalWave(const uint8_t* bytes, size_t size) {
  if (!bytes || size <= WAVE_HEADER_BYTES || size > MAX_CLIP_BYTES || (size & 1)) return false;
  return !memcmp(bytes, "RIFF", 4) && wave32(bytes + 4) == size - 8 &&
    !memcmp(bytes + 8, "WAVEfmt ", 8) && wave32(bytes + 16) == 16 &&
    wave16(bytes + 20) == 1 && wave16(bytes + 22) == 1 && wave32(bytes + 24) == CLIP_RATE &&
    wave32(bytes + 28) == CLIP_RATE * 2 && wave16(bytes + 32) == 2 && wave16(bytes + 34) == 16 &&
    !memcmp(bytes + 36, "data", 4) && wave32(bytes + 40) == size - WAVE_HEADER_BYTES;
}
class WavePlayer {
public:
  void start(const uint8_t* bytes, size_t size, uint8_t volume) {
    data_ = canonicalWave(bytes, size) && volume <= 100 ? bytes + WAVE_HEADER_BYTES : nullptr;
    frames_ = data_ ? (size - WAVE_HEADER_BYTES) / 2 : 0; position_ = 0;
    gain_ = uint32_t(volume) * volume;
  }
  size_t render(int16_t* stereo, size_t frames) {
    size_t written = 0;
    while (written < frames && position_ < frames_) {
      const uint16_t raw = wave16(data_ + position_ * 2);
      const int32_t sample = raw <= 32767 ? int32_t(raw) : int32_t(raw) - 65536;
      const size_t remaining = frames_ - 1 - position_;
      const size_t edge = position_ < remaining ? position_ : remaining;
      const int32_t ramp = edge < 64 ? int32_t(edge) : 64;
      const int16_t value = int16_t(sample * int32_t(gain_) / 10000 * ramp / 64);
      stereo[written * 2] = stereo[written * 2 + 1] = value;
      ++written; ++position_;
    }
    return written;
  }
private:
  const uint8_t* data_ = nullptr;
  size_t frames_ = 0, position_ = 0;
  uint32_t gain_ = 0;
};
} // namespace ofe_audio
