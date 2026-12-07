#pragma once
#include <stddef.h>
#include <stdint.h>

namespace ofe_audio {
enum class Event : uint8_t { None, Startup, Warning, Error, Critical };
enum class Sound : uint8_t {
  Off, Beep, Double, Rising, Falling, Melody,
  Chime, Triple, Attention, Alternating, Confirm, Sonar,
  Custom1, Custom2, Custom3, Custom4, Count
};
constexpr uint8_t SOUND_MAX = uint8_t(Sound::Count) - 1;
constexpr bool customSound(Sound sound) { return sound >= Sound::Custom1 && sound <= Sound::Custom4; }
constexpr uint8_t customSlot(Sound sound) { return uint8_t(sound) - uint8_t(Sound::Custom1); }
static_assert(uint8_t(Sound::Count) <= 16, "Persisted and queued sounds use four bits");
struct Config {
  bool enabled = false;
  uint8_t volume = 20;
  Sound sounds[4] = {Sound::Melody, Sound::Beep, Sound::Double, Sound::Falling};
  uint8_t repeat = 0;
};
inline bool valid(const Config& c) {
  if (c.volume > 100 || c.repeat > 4) return false;
  for (auto s : c.sounds) if (s >= Sound::Count) return false;
  return true;
}
inline uint32_t pack(const Config& c) {
  uint32_t value = uint32_t(c.enabled) | (uint32_t(c.volume) << 1) | (uint32_t(c.repeat) << 24);
  for (unsigned i = 0; i < 4; ++i) value |= uint32_t(c.sounds[i]) << (8 + 4 * i);
  return value;
}
inline Config unpack(uint32_t value) {
  Config c;
  c.enabled = value & 1; c.volume = (value >> 1) & 127; c.repeat = (value >> 24) & 7;
  for (unsigned i = 0; i < 4; ++i) c.sounds[i] = Sound((value >> (8 + 4 * i)) & 15);
  return valid(c) && !(value & 0xF8000000U) ? c : Config{};
}
constexpr size_t CONFIG_BYTES = 7;
inline void encode(const Config& c, uint8_t (&bytes)[CONFIG_BYTES]) {
  const uint32_t value = pack(c);
  bytes[0] = 0xA8; bytes[1] = 2; bytes[6] = 0;
  for (unsigned i = 0; i < 4; ++i) bytes[2 + i] = uint8_t(value >> (8 * i));
  for (unsigned i = 0; i < 6; ++i) bytes[6] ^= bytes[i];
}
inline bool decode(const uint8_t* bytes, size_t size, Config& c) {
  if (!bytes || size != CONFIG_BYTES || bytes[0] != 0xA8 || (bytes[1] != 1 && bytes[1] != 2)) return false;
  uint8_t check = 0;
  for (size_t i = 0; i < size; ++i) check ^= bytes[i];
  uint32_t value = 0;
  for (unsigned i = 0; i < 4; ++i) value |= uint32_t(bytes[2 + i]) << (8 * i);
  if (check) return false;
  Config result;
  if (bytes[1] == 1) {
    result.enabled = value & 1; result.volume = (value >> 1) & 127; result.repeat = (value >> 20) & 7;
    if (value & 0xFF800000U) return false;
    for (unsigned i = 0; i < 4; ++i) {
      const uint8_t sound = (value >> (8 + 3 * i)) & 7;
      if (sound > 5) return false;
      result.sounds[i] = Sound(sound);
    }
    if (!valid(result)) return false;
  } else {
    result = unpack(value);
    if (pack(result) != value) return false;
  }
  c = result; return true;
}
inline uint32_t repeatMs(uint8_t repeat) {
  constexpr uint32_t values[] = {0, 15000, 30000, 60000, 120000};
  return repeat < 5 ? values[repeat] : 0;
}

// Stable identities, added fault bits and escalation trigger sounds; clearing
// alarms, telemetry refreshes and address changes do not. Storage is bounded.
template<size_t Capacity> class AlarmEdges {
public:
  void begin() { candidate_ = Event::None; critical_ = false; for (auto& e : entries_) e.seen = false; }
  void observe(uint64_t uid, uint32_t bits, Event level) {
    if (!bits || level < Event::Warning || level > Event::Critical) return;
    critical_ |= level == Event::Critical;
    Entry* entry = nullptr;
    for (auto& e : entries_) if (e.used && e.uid == uid) { entry = &e; break; }
    if (!entry) for (auto& e : entries_) if (!e.used) { entry = &e; break; }
    if (!entry) return;
    if (!entry->used || (bits & ~entry->bits) || level > entry->level)
      if (level > candidate_) candidate_ = level;
    *entry = {uid, bits, level, true, true};
  }
  Event end(uint32_t now, const Config& config, bool allowed) {
    for (auto& e : entries_) if (!e.seen) e.used = false;
    const uint32_t repeat = repeatMs(config.repeat);
    Event event = candidate_;
    if (event == Event::None && critical_ && repeat && (!sent_ || uint32_t(now - last_ms_) >= repeat))
      event = Event::Critical;
    if (!allowed || !config.enabled || !config.volume || event == Event::None) return Event::None;
    if (config.sounds[uint8_t(event) - 1] == Sound::Off) return Event::None;
    if (sent_ && event <= last_level_ && uint32_t(now - last_ms_) < 2000) return Event::None;
    sent_ = true; last_ms_ = now; last_level_ = event; return event;
  }
private:
  struct Entry { uint64_t uid = 0; uint32_t bits = 0; Event level = Event::None; bool used = false, seen = false; };
  Entry entries_[Capacity]{};
  Event candidate_ = Event::None, last_level_ = Event::None;
  uint32_t last_ms_ = 0;
  bool critical_ = false, sent_ = false;
};
} // namespace ofe_audio
