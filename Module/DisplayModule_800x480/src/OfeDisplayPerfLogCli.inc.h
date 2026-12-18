#pragma once
static bool serial_cli_perf_auto(const char* command) {
  const auto result = display_perf_log.command(command);
  if (result == OfeDisplayPerfLog::Result::NotCommand) return false;
  if (result == OfeDisplayPerfLog::Result::Invalid)
    debug_println("Usage: perf auto [on|off|status]");
  else debug_printf("PERF AUTO: %s (RAM only; off after restart)\n", display_perf_log.enabled() ? "on" : "off");
  return true;
}
