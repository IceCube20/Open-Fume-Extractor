#pragma once
#include "MasterAudioPolicy.h"

namespace ofe_audio {
constexpr uint32_t SAMPLE_RATE = 16000;
struct Note { uint16_t hz, ms; };
struct Sequence { const Note* notes; uint8_t count; };
inline Sequence sequence(Sound sound) {
  static constexpr Note beep[] = {{880, 140}};
  static constexpr Note twice[] = {{660, 100}, {0, 90}, {660, 100}};
  static constexpr Note rising[] = {{523, 100}, {659, 100}, {784, 160}};
  static constexpr Note falling[] = {{880, 100}, {659, 100}, {440, 180}};
  static constexpr Note melody[] = {{523, 110}, {659, 110}, {784, 140}, {1047, 230}};
  static constexpr Note chime[] = {{660, 700}, {0, 100}, {523, 900}};
  static constexpr Note triple[] = {{784, 90}, {0, 80}, {784, 90}, {0, 80}, {784, 90}};
  static constexpr Note attention[] = {{440, 110}, {0, 90}, {880, 200}};
  static constexpr Note alternating[] = {{660, 180}, {990, 180}, {660, 180}, {990, 180}};
  static constexpr Note confirm[] = {{659, 80}, {1047, 120}};
  static constexpr Note sonar[] = {{1175, 120}, {0, 180}, {1175, 120}};
  switch (sound) {
    case Sound::Beep: return {beep, 1};
    case Sound::Double: return {twice, 3};
    case Sound::Rising: return {rising, 3};
    case Sound::Falling: return {falling, 3};
    case Sound::Melody: return {melody, 4};
    case Sound::Chime: return {chime, 2};
    case Sound::Triple: return {triple, 5};
    case Sound::Attention: return {attention, 3};
    case Sound::Alternating: return {alternating, 4};
    case Sound::Confirm: return {confirm, 2};
    case Sound::Sonar: return {sonar, 3};
    default: return {nullptr, 0};
  }
}
class Synth {
public:
  void start(Sound sound, uint8_t volume) {
    sequence_ = sequence(sound); index_ = 0; position_ = 0; phase_ = 0;
    gong_ = sound == Sound::Chime;
    amplitude_ = int32_t(14000UL * volume * volume / 10000UL);
    if (!volume || volume > 100) sequence_ = {};
  }
  size_t render(int16_t* stereo, size_t frames) {
    size_t written = 0;
    while (written < frames && index_ < sequence_.count) {
      const auto note = sequence_.notes[index_];
      const uint32_t samples = uint32_t(note.ms) * SAMPLE_RATE / 1000;
      const uint32_t step = uint32_t((uint64_t(note.hz) << 32) / SAMPLE_RATE);
      if (position_ >= samples) { ++index_; position_ = phase_ = 0; continue; }
      const uint32_t edge = position_ < samples - 1 - position_ ? position_ : samples - 1 - position_;
      const int32_t ramp = edge < 64 ? int32_t(edge) : 64;
      int32_t tone = sine(phase_ >> 26);
      if (gong_) {
        tone = (tone * 4 + sine(uint8_t((phase_ >> 25) & 63))) / 5;
        const int32_t decay = int32_t(uint64_t(samples - position_) * 1024 / samples);
        tone = tone * decay / 1024 * decay / 1024;
      }
      const int16_t value = note.hz ? int16_t((tone * amplitude_ / 32768) * ramp / 64) : 0;
      stereo[written * 2] = stereo[written * 2 + 1] = value;
      phase_ += step; ++position_; ++written;
    }
    return written;
  }
private:
  static int16_t sine(uint8_t index) {
    static constexpr int16_t quarter[] = {0,3212,6393,9512,12539,15446,18204,20787,23170,25330,27245,28898,30273,31356,32137,32610,32767};
    const uint8_t quadrant = index >> 4, offset = index & 15;
    const int16_t value = quarter[(quadrant & 1) ? 16 - offset : offset];
    return quadrant & 2 ? -value : value;
  }
  Sequence sequence_{};
  uint8_t index_ = 0;
  uint32_t position_ = 0, phase_ = 0;
  int32_t amplitude_ = 0;
  bool gong_ = false;
};
} // namespace ofe_audio
