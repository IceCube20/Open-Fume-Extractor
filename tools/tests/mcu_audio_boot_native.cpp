#include "MasterAudioPolicy.h"
#include <atomic>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
#define WEB_ENABLE 1
static uint32_t clock_ms = 100;
static uint32_t millis() { return clock_ms; }
static ofe_audio::Config audio_config;
static std::vector<ofe_audio::Event> events;
static bool suspended = false;
namespace ofe_audio {
Config configuration() { return audio_config; }
void suspend(bool value) { suspended = value; }
bool request(Event event) {
  if (!audio_config.enabled || !audio_config.volume || suspended || audio_config.sounds[uint8_t(event)-1] == Sound::Off) return false;
  events.push_back(event); return true;
}
}
constexpr uint32_t CAP_JBC_BUS = 1;
struct AlarmState {
  uint16_t faults = 0;
  bool offline = false, connection_warning = false, connection_error = false;
  bool error() const { return offline || connection_error || faults; }
  bool warning() const { return connection_warning; }
};
struct ModuleRecord {
  uint64_t uid = 1;
  uint32_t firmware_recovery_started_ms = 0, caps = 0;
  uint8_t addr = 0x20;
  bool firmware_recovery_pending = false, online = true;
};
struct ModuleRegistry {
  static constexpr size_t MAX_MODULES = 32;
  uint8_t count() const { return 0; }
  const ModuleRecord& at(uint8_t) const { static ModuleRecord module; return module; }
} registry;
struct Scheduler {
  bool scanning = true;
  bool firmwareUpdateActive() const { return false; }
  bool scanJobActive() const { return scanning; }
  bool mainInputSourceAvailable() const { return false; }
  uint8_t outputAddr() const { return 0; }
  uint8_t preferredOutputAddr() const { return 0; }
  uint16_t systemJbcError() const { return 0; }
  AlarmState moduleAlarmState(const ModuleRecord&) const { return {}; }
} scheduler;
static bool master_update_active = false;
static std::atomic<uint32_t> master_update_restart_due_ms{0};
struct Hosted { bool busy() const { return false; } };
static Hosted& hosted_c6() { static Hosted hosted; return hosted; }
#include "audio_tick_fixture.h"
int main(int argc, char** argv) {
  assert(argc == 2);
  const bool enabled = strcmp(argv[1], "disabled") != 0;
  const bool muted = strcmp(argv[1], "muted") == 0;
  const bool updating = strcmp(argv[1], "updating") == 0;
  audio_config.enabled = enabled;
  if (muted) audio_config.sounds[0] = ofe_audio::Sound::Off;
  master_update_active = updating;
  master_audio_tick();
  if (updating) {
    assert(events.empty() && suspended);
    master_update_active = false; clock_ms = 1000; master_audio_tick();
  }
  assert(!suspended);
  if (enabled && !muted) assert(events.size() == 1 && events[0] == ofe_audio::Event::Startup);
  else assert(events.empty());
  const auto startup_events = events.size();
  clock_ms = 2000; master_audio_tick();
  assert(events.size() == startup_events);
  clock_ms = 20000; master_audio_tick();
  assert(events.size() == startup_events); // Initial scan still running: no alarms.
  scheduler.scanning = false;
  clock_ms = 21000; master_audio_tick();
  assert(events.size() == startup_events + size_t(enabled));
  if (enabled) assert(events.back() == ofe_audio::Event::Warning);
  clock_ms = 22000; master_audio_tick();
  assert(events.size() == startup_events + size_t(enabled));
  master_update_active = true; clock_ms = 23000; master_audio_tick();
  assert(suspended);
  master_update_active = false; clock_ms = 24000; master_audio_tick();
  assert(!suspended && events.size() == startup_events + size_t(enabled));
  std::printf("PASS: actual MCU audio tick: early single startup, scan/alarm grace, %s\n", argv[1]);
}
