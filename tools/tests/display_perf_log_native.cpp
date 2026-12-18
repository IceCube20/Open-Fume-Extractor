#include <cassert>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <iostream>
#include <string>
#include <thread>
#include "OfeDisplayPerfLog.h"

static OfeDisplayPerfLog display_perf_log;
static std::string printed;
static void debug_println(const char* line) { printed += line; printed += '\n'; }
static void debug_printf(const char* fmt, ...) {
  char line[256];
  va_list args;
  va_start(args, fmt);
  const int count = vsnprintf(line, sizeof(line), fmt, args);
  va_end(args);
  assert(count >= 0 && count < int(sizeof(line)));
  printed += line;
}
#include "OfeDisplayPerfLogCli.inc.h"

int main() {
  using Result = OfeDisplayPerfLog::Result;
  assert(!display_perf_log.enabled());
  for (const char* command : {static_cast<const char*>(nullptr), "", "perf", "perf detail", "perf reset", "perf automatic on", "perf autofoo"}) {
    assert(display_perf_log.command(command) == Result::NotCommand);
    assert(!display_perf_log.enabled());
  }
  assert(serial_cli_perf_auto("perf auto"));
  assert(printed == "PERF AUTO: off (RAM only; off after restart)\n");
  printed.clear();
  assert(serial_cli_perf_auto("perf auto on") && display_perf_log.enabled());
  assert(printed == "PERF AUTO: on (RAM only; off after restart)\n");
  assert(display_perf_log.command("perf auto\t\tstatus") == Result::Status && display_perf_log.enabled());
  for (const char* command : {"perf auto maybe", "perf auto off extra", "perf auto 1"}) {
    printed.clear();
    assert(serial_cli_perf_auto(command) && display_perf_log.enabled());
    assert(printed == "Usage: perf auto [on|off|status]\n");
  }
  assert(serial_cli_perf_auto("perf auto off") && !display_perf_log.enabled());
  assert(display_perf_log.command("perf auto   on") == Result::Status && display_perf_log.enabled());
  assert(!serial_cli_perf_auto("perf") && display_perf_log.enabled());
  std::atomic<bool> done{false};
  std::thread cli([&] {
    for (int i = 0; i < 100000; ++i) {
      assert(display_perf_log.command("perf auto on") == Result::Status);
      assert(display_perf_log.command("perf auto off") == Result::Status);
    }
    done = true;
  });
  while (!done) (void)display_perf_log.enabled();
  cli.join();
  assert(!display_perf_log.enabled());
  OfeDisplayPerfLog restarted;
  assert(!restarted.enabled());
  std::cout << "PASS: default off, exact commands, invalid input, CLI output and concurrent on/off\n";
}
