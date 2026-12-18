#pragma once
static const char* serial_cli_bus_wifi_phase(OfeDisplayTransportDiagnostics::WifiPhase phase) {
  using Phase = OfeDisplayTransportDiagnostics::WifiPhase;
  switch (phase) {
    case Phase::Wired: return "wired";
    case Phase::Unconfigured: return "unconfigured";
    case Phase::LinkDown: return "link-down";
    case Phase::Resolving: return "resolving";
    case Phase::Hello: return "hello";
    case Phase::Proof: return "proof";
    case Phase::Connected: return "connected";
    case Phase::WiredUpdate: return "wired-ota";
    case Phase::WiredHoldoff: return "wired-holdoff";
    default: return "unknown";
  }
}
static void serial_cli_print_bus_wifi_state(const char* label, const OfeDisplayTransportDiagnostics::WifiState& s) {
  debug_printf("BUS PEAK %s: phase=%s gen=%lu mode=%u wifi=%u socket=%u retry=%u scan=%u save=%u ota=%u\n",
    label, serial_cli_bus_wifi_phase(s.phase), (unsigned long)s.generation,
    (unsigned)s.mode, (unsigned)s.wifi, (unsigned)s.socket, (unsigned)s.retry,
    (unsigned)s.scanning, (unsigned)s.saving, (unsigned)s.update);
}
static void serial_cli_print_bus_diagnostics() {
  const auto snapshot = displayTransportDiagnostics().snapshot();
  const uint32_t now = millis();
  static const char* const names[] = { "status-mutex", "detail-mutex", "bus-poll-gap", "wifi-rx-gap" };
  debug_printf("BUS DIAG: window=%lu ms retry-deferrals=%lu (poll attempts, not packets)\n",
    (unsigned long)(uint32_t(now - snapshot.reset_at_ms)), (unsigned long)snapshot.retry_deferrals);
  for (uint8_t i = 0; i < OfeDisplayTransportDiagnostics::MetricCount; ++i) {
    const auto& s = snapshot.samples[i];
    debug_printf("BUS DIAG %s: n=%lu avg=%.3f ms max=%.3f ms max-age=%lu ms >10/50/100ms=%lu/%lu/%lu\n",
      names[i], (unsigned long)s.count, s.count ? double(s.total_us) / s.count / 1000.0 : 0.0,
      s.max_us / 1000.0, s.count ? (unsigned long)(uint32_t(now - s.max_at_ms)) : 0UL,
      (unsigned long)s.over_10ms, (unsigned long)s.over_50ms, (unsigned long)s.over_100ms);
  }
  if (snapshot.samples[OfeDisplayTransportDiagnostics::BusPollGap].count) {
    const auto& peak = snapshot.bus_peak;
    const auto& command = peak.command;
    if (command.valid) {
      debug_printf("BUS PEAK last-frame: CMD=0x%02X SEQ=0x%02X SRC=0x%02X DST=0x%02X via=%s age-at-peak=%lu ms seen-in-gap=%u\n",
        (unsigned)command.cmd, (unsigned)command.seq, (unsigned)command.src, (unsigned)command.dst,
        command.network ? "WLAN" : "RS485",
        (unsigned long)(uint32_t(snapshot.samples[OfeDisplayTransportDiagnostics::BusPollGap].max_at_ms - command.at_ms)),
        (unsigned)peak.command_in_gap);
    } else debug_println("BUS PEAK last-frame: none");
    serial_cli_print_bus_wifi_state("poll-start", peak.before);
    serial_cli_print_bus_wifi_state("next-poll-start", peak.after);
    debug_printf("BUS PEAK session-change=%u (reset or READY between poll entries)\n",
      (unsigned)(peak.before.generation != peak.after.generation));
  }
  debug_println("BUS DIAG: includes OTA/settings; RX gaps are recvfrom call intervals, not packet age");
}
