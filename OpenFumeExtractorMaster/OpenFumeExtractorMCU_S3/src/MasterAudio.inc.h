#pragma once
#if defined(CONFIG_IDF_TARGET_ESP32P4)
static bool save_audio_config(const ofe_audio::Config& config) {
  MqttConfigGuard guard;
  if (!guard.locked()) return false;
  Preferences prefs;
  if (!MasterSettingsStore::saveAudio(prefs, config)) return false;
  ofe_audio::configure(config); return true;
}
static void master_audio_tick() {
  static uint32_t started = millis(), last = 0;
  static bool startup = false, alarms_started = false;
  static ofe_audio::AlarmEdges<ModuleRegistry::MAX_MODULES + 2> alarms;
  const uint32_t now = millis();
  const bool busy = scheduler.firmwareUpdateActive()
#if WEB_ENABLE
    || master_update_active || master_update_restart_due_ms.load() || hosted_c6().busy()
#endif
    ;
  ofe_audio::suspend(busy);
  if (busy) return;
  if (!startup) { startup = true; ofe_audio::request(ofe_audio::Event::Startup); }
  if (uint32_t(now - started) < 15000 || (!alarms_started && scheduler.scanJobActive()) || uint32_t(now - last) < 250) return;
  last = now; alarms_started = true;
  alarms.begin();
  uint32_t missing = (!scheduler.mainInputSourceAvailable() ? 1U : 0U) | (!scheduler.outputAddr() ? 2U : 0U);
  alarms.observe(0, missing, ofe_audio::Event::Warning);
  bool has_jbc = false, output_fault = false;
  for (uint8_t i = 0; i < registry.count(); ++i) {
    const auto& module = registry.at(i);
    if (module.firmware_recovery_pending && uint32_t(now - module.firmware_recovery_started_ms) < 15000) continue;
    const auto state = scheduler.moduleAlarmState(module);
    has_jbc |= module.online && (module.caps & CAP_JBC_BUS);
    output_fault |= module.online && module.addr == scheduler.outputAddr() && state.faults;
    const bool required = module.addr == scheduler.outputAddr() || module.addr == scheduler.preferredOutputAddr();
    const auto level = state.error() ? (required ? ofe_audio::Event::Critical : ofe_audio::Event::Error) : ofe_audio::Event::Warning;
    const uint32_t bits = state.faults | (uint32_t(state.offline) << 16) |
      (uint32_t(state.connection_warning) << 17) | (uint32_t(state.connection_error) << 18);
    if (state.error() || state.warning()) alarms.observe(module.uid, bits, level);
  }
  const uint16_t jbc = scheduler.systemJbcError();
  if (scheduler.outputAddr() && has_jbc && !output_fault && jbc)
    alarms.observe(UINT64_MAX, jbc, (jbc & uint16_t(~2U)) ? ofe_audio::Event::Critical : ofe_audio::Event::Warning);
  const auto event = alarms.end(now, ofe_audio::configuration(), true);
  if (event != ofe_audio::Event::None) ofe_audio::request(event);
}
#endif
