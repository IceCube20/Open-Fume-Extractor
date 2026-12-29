#pragma once
static void serial_cli_print_timer_record(const ofe_p4_timer_diag::Snapshot& s, const char* label) {
  debug_printf("TIMER DIAG %s: FW=%u.%u.%u samples=%u IRQ=core%u ticks=%u Hz\n", label,
    unsigned(s.firmware >> 16), unsigned((s.firmware >> 8) & 255U), unsigned(s.firmware & 255U),
    unsigned(s.samples), unsigned(s.irq_core), unsigned(s.tick_hz));
  debug_printf("TIMER DIAG clocks us: GPT=%llu ESP=%llu delta=%u/%u max-gap=%u max-skew=%u\n",
    (unsigned long long)((uint64_t(s.hardware_hi) << 32) | s.hardware_lo),
    (unsigned long long)((uint64_t(s.system_hi) << 32) | s.system_lo),
    unsigned(s.delta_hardware_us), unsigned(s.delta_system_us), unsigned(s.max_irq_gap_us), unsigned(s.max_clock_skew_us));
  debug_printf("TIMER DIAG ticks: counts=%u/%u delta=%u/%u no-progress-us=%u/%u max=%u/%u\n",
    unsigned(s.ticks[0]), unsigned(s.ticks[1]), unsigned(s.delta_ticks[0]), unsigned(s.delta_ticks[1]),
    unsigned(s.stalled_us[0]), unsigned(s.stalled_us[1]), unsigned(s.max_stalled_us[0]), unsigned(s.max_stalled_us[1]));
  debug_printf("TIMER DIAG flags: now=0x%X seen=0x%X anomaly-samples=%u rearm=0x%X\n",
    unsigned(s.flags), unsigned(s.sticky_flags), unsigned(s.anomaly_samples), unsigned(s.rearm_error));
  if (s.fault_sample) debug_printf("TIMER DIAG last anomaly: sample=%u GPT=%llu ESP=%llu flags=0x%X\n",
    unsigned(s.fault_sample),
    (unsigned long long)((uint64_t(s.fault_hardware_hi) << 32) | s.fault_hardware_lo),
    (unsigned long long)((uint64_t(s.fault_system_hi) << 32) | s.fault_system_lo), unsigned(s.fault_flags));
}

static void serial_cli_print_timer_diagnostics(bool previous) {
  ofe_p4_timer_diag::Snapshot sample{};
  if (!previous) debug_printf("TIMER DIAG: %s start-error=0x%X period=50 ms; no watchdog changes\n",
    ofe_p4_timer_diag::enabled() ? "running" : "disabled/unavailable", unsigned(ofe_p4_timer_diag::startError()));
  const bool have = previous ? ofe_p4_timer_diag::previous(sample) : ofe_p4_timer_diag::current(sample);
  if (have) serial_cli_print_timer_record(sample, previous ? "previous boot" : "current boot");
  else debug_println(previous ? "TIMER DIAG: no valid previous-boot record" : "TIMER DIAG: no current sample");
  debug_println("TIMER DIAG bits: 1=ESP backwards 2=clock skew 4=IRQ gap 8/10=core0/1 tick stalled 20=rearm (hex)");
  debug_println("TIMER DIAG: cache/flash pauses included; no flags do not rule out a simultaneous IRQ freeze");
}
