#include "MasterAudioSynth.h"
#include "MasterAudioQueue.h"
#include "MasterAudioWave.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <vector>
using namespace ofe_audio;

static Event scan(AlarmEdges<4>& edges, Config c, uint32_t now, uint64_t uid,
                  uint32_t bits, Event level, bool allowed = true) {
  edges.begin(); edges.observe(uid, bits, level); return edges.end(now, c, allowed);
}
static std::vector<int16_t> waveform(Sound sound, uint8_t volume, size_t chunk) {
  Synth synth; synth.start(sound, volume);
  std::vector<int16_t> all, buffer(chunk * 2);
  for (;;) {
    const size_t count = synth.render(buffer.data(), chunk);
    if (!count) break;
    assert(count <= chunk);
    all.insert(all.end(), buffer.begin(), buffer.begin() + count * 2);
    assert(all.size() < SAMPLE_RATE * 4);
  }
  return all;
}
int main() {
  Config config;
  assert(!config.enabled && config.volume == 20 && config.repeat == 0);
  for (uint8_t v = 0; v <= 100; ++v) for (uint8_t s = 0; s <= SOUND_MAX; ++s) for (uint8_t r = 0; r < 5; ++r) {
    Config c; c.enabled = v % 2; c.volume = v; c.repeat = r;
    for (auto& tone : c.sounds) tone = Sound(s);
    uint8_t data[CONFIG_BYTES]; encode(c, data); Config loaded;
    assert(decode(data, sizeof(data), loaded) && pack(loaded) == pack(c));
    for (size_t byte = 0; byte < sizeof(data); ++byte) for (uint8_t bit = 1; bit; bit <<= 1) {
      data[byte] ^= bit; assert(!decode(data, sizeof(data), loaded)); data[byte] ^= bit;
    }
    assert(!decode(data, sizeof(data) - 1, loaded));
  }
  assert(!decode(nullptr, CONFIG_BYTES, config));
  const uint8_t legacy[CONFIG_BYTES] = {0xA8, 1, 0x4B, 0x8D, 0x28, 0, 0x47};
  Config migrated;
  assert(decode(legacy, sizeof(legacy), migrated));
  Config original; original.enabled = true; original.volume = 37; original.repeat = 2;
  assert(pack(migrated) == pack(original));
  uint8_t upgraded[CONFIG_BYTES]; encode(migrated, upgraded);
  assert(upgraded[1] == 2 && decode(upgraded, sizeof(upgraded), migrated));
  assert(pack(migrated) == pack(original));
  for (uint8_t version = 1; version <= 2; ++version) {
    uint8_t invalid[CONFIG_BYTES] = {0xA8, version, 0, 0, 0, 0x80, 0};
    for (unsigned i = 0; i < 6; ++i) invalid[6] ^= invalid[i];
    assert(!decode(invalid, sizeof(invalid), migrated));
  }
  config.volume = 101; assert(!valid(config)); config = Config{};
  config.sounds[1] = Sound::Count; assert(!valid(config)); config = Config{};
  config.repeat = 5; assert(!valid(config)); config = Config{};
  config.enabled = true;
  AlarmEdges<4> edges;
  assert(scan(edges, config, 100, 12, 1, Event::Warning) == Event::Warning);
  assert(scan(edges, config, 5000, 12, 1, Event::Warning) == Event::None);
  assert(scan(edges, config, 6000, 12, 3, Event::Warning) == Event::Warning);
  assert(scan(edges, config, 6100, 12, 3, Event::Error) == Event::Error);
  assert(scan(edges, config, 6200, 12, 3, Event::Critical) == Event::Critical);
  assert(scan(edges, config, 8000, 12, 3, Event::Critical) == Event::None);
  assert(scan(edges, config, 9000, 12, 1, Event::Warning) == Event::None);
  assert(scan(edges, config, 10000, 12, 0, Event::None) == Event::None);
  assert(scan(edges, config, 11000, 12, 1, Event::Warning) == Event::Warning);
  assert(scan(edges, config, 14000, 13, 1, Event::Warning) == Event::Warning);
  config.repeat = 1;
  assert(scan(edges, config, 15000, 13, 1, Event::Critical) == Event::Critical);
  assert(scan(edges, config, 29999, 13, 1, Event::Critical) == Event::None);
  assert(scan(edges, config, 30000, 13, 1, Event::Critical) == Event::Critical);
  assert(scan(edges, config, 45000, 13, 0, Event::None) == Event::None);
  AlarmEdges<4> wrap;
  assert(scan(wrap, config, UINT32_MAX - 100, 1, 1, Event::Critical) == Event::Critical);
  assert(scan(wrap, config, 14898, 1, 1, Event::Critical) == Event::None);
  assert(scan(wrap, config, 14899, 1, 1, Event::Critical) == Event::Critical);
  AlarmEdges<4> quiet;
  Config off;
  assert(scan(quiet, off, 1, 1, 1, Event::Critical) == Event::None);
  assert(scan(quiet, config, 1000, 1, 1, Event::Warning, false) == Event::None);
  config.volume = 0;
  assert(scan(quiet, config, 2000, 1, 3, Event::Critical) == Event::None);
  config.volume = 20; config.sounds[3] = Sound::Off;
  assert(scan(quiet, config, 50000, 1, 3, Event::Critical) == Event::None);
  config = Config{}; config.enabled = true;
  quiet.begin(); quiet.observe(1, 1, Event::Warning); quiet.observe(2, 1, Event::Critical);
  assert(quiet.end(60000, config, true) == Event::Critical);
  for (uint8_t i = 1; i < uint8_t(Sound::Custom1); ++i) {
    const auto sound = Sound(i);
    const auto notes = sequence(sound);
    size_t frames = 0;
    for (uint8_t n = 0; n < notes.count; ++n) frames += notes.notes[n].ms * SAMPLE_RATE / 1000;
    const auto full = waveform(sound, 100, 160);
    assert(full.size() == frames * 2 && full == waveform(sound, 100, 7));
    assert(full.front() == 0 && full.back() == 0);
    assert(*std::max_element(full.begin(), full.end()) > (sound == Sound::Chime ? 8000 : 12000));
    for (size_t n = 0; n < full.size(); n += 2) { assert(full[n] == full[n + 1]); assert(std::abs(int(full[n])) <= 14000); }
    const auto quiet_wave = waveform(sound, 20, 160);
    assert(*std::max_element(quiet_wave.begin(), quiet_wave.end()) <= 560);
  }
  assert(waveform(Sound::Off, 100, 160).empty());
  assert(waveform(Sound::Melody, 0, 160).empty());
  assert(waveform(Sound::Melody, 101, 160).empty());
  assert(waveform(Sound(255), 20, 160).empty());
  const uint32_t startup = uint32_t(Sound::Melody) | (20U << 8) | (2U << 16);
  const uint32_t warning = uint32_t(Sound::Beep) | (20U << 8) | (3U << 16);
  const uint32_t error = uint32_t(Sound::Double) | (20U << 8) | (4U << 16);
  const uint32_t critical = uint32_t(Sound::Alternating) | (20U << 8) | (5U << 16);
  for (const auto alarm : {warning, error, critical}) {
    PendingSounds mailbox;
    assert(mailbox.push(startup) && mailbox.push(alarm));
    assert(mailbox.take() == startup);
    assert(mailbox.next() == alarm);
    assert(preempts(startup, mailbox.next()) == (alarm == critical));
    mailbox.discardLower(startup);
    assert(mailbox.take() == alarm && mailbox.take() == 0);
    assert(mailbox.push(alarm) && mailbox.push(startup));
    assert(mailbox.take() == startup && mailbox.take() == alarm);
    assert(mailbox.push(startup));
    const auto initializing = mailbox.take();
    assert(mailbox.push(alarm));
    assert(preempts(initializing, mailbox.next()) == (alarm == critical));
    mailbox.clear(); assert(!mailbox.take() && !mailbox.next());
  }
  PendingSounds mailbox;
  assert(mailbox.push(critical) && !mailbox.push(warning));
  assert(mailbox.take() == critical);
  assert(mailbox.push(warning)); mailbox.discardLower(critical);
  assert(!mailbox.take() && !preempts(critical, 0));
  assert(preempts(warning, critical) && !preempts(critical, warning));
  std::puts("PASS: audio v1/v2 settings, alarm edges/repeats/rollover, all sounds and startup/priority mailbox");
}
