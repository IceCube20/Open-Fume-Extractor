#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <future>
#include <iostream>
#include <string>
#include <thread>
#include "OfeDisplayTransportDiagnostics.h"
#include "OfeDisplayStatusExchange.h"
#include "OfeDisplayDetailExchange.h"

static std::string printed;
uint32_t millis() { return 1000; }
static void debug_printf(const char* fmt, ...) {
  char line[512];
  va_list args;
  va_start(args, fmt);
  const int count = vsnprintf(line, sizeof(line), fmt, args);
  va_end(args);
  assert(count >= 0 && count < int(sizeof(line)));
  printed += line;
}
static void debug_println(const char* text) { printed += text; printed += '\n'; }
#include "OfeDisplayTransportDiagnosticsCli.inc.h"

TaskHandle_t xTaskGetCurrentTaskHandle() { static thread_local int identity; return &identity; }
SemaphoreHandle_t xSemaphoreCreateMutex() { return new std::mutex; }
int xSemaphoreTake(SemaphoreHandle_t p, uint32_t timeout) {
  auto& mutex = *static_cast<std::mutex*>(p);
  if (!timeout) return mutex.try_lock() ? pdTRUE : 0;
  mutex.lock(); return pdTRUE;
}
void xSemaphoreGive(SemaphoreHandle_t p) { static_cast<std::mutex*>(p)->unlock(); }

static void counters() {
  OfeDisplayTransportDiagnostics d;
  d.reset(10);
  d.record(d.StatusMutex, 10000, 11);
  d.record(d.StatusMutex, 50001, 12);
  d.record(d.StatusMutex, 100001, 13);
  auto s = d.snapshot().samples[d.StatusMutex];
  assert(s.count == 3 && s.total_us == 160002 && s.max_us == 100001 && s.max_at_ms == 13);
  assert(s.over_10ms == 2 && s.over_50ms == 2 && s.over_100ms == 1);
  d.pollBus(UINT32_MAX - 999, 20);
  d.pollBus(1001, 22);
  assert(d.snapshot().samples[d.BusPollGap].max_us == 2001);
  d.pollWifi(100, 30);
  d.pollWifi(200, 31);
  d.breakWifiSeries();
  d.pollWifi(10000000, 10000);
  d.pollWifi(10000200, 10001);
  s = d.snapshot().samples[d.WifiRxGap];
  assert(s.count == 2 && s.total_us == 300 && s.max_us == 200);
  d.retryDeferred();
  assert(d.snapshot().retry_deferrals == 1);
  d.reset(99);
  auto all = d.snapshot();
  assert(all.reset_at_ms == 99 && all.retry_deferrals == 0);
  for (const auto& metric : all.samples) assert(metric.count == 0 && metric.total_us == 0);
  d.pollBus(123, 100);
  d.pollWifi(123, 100);
  assert(d.snapshot().samples[d.BusPollGap].count == 0);
  assert(d.snapshot().samples[d.WifiRxGap].count == 0);
  for (int i = 0; i < 100000; ++i) d.record(d.DetailMutex, 100000, 110);
  assert(d.snapshot().samples[d.DetailMutex].total_us == 10000000000ULL);
}

static void concurrent_reads_and_resets() {
  OfeDisplayTransportDiagnostics d;
  std::atomic<bool> done{false};
  auto writer = std::async(std::launch::async, [&] {
    for (uint32_t i = 1; i < 100000; ++i) {
      d.noteCommand(uint8_t(i), uint8_t(i ^ 0x55), 1, 0x41, true, i);
      d.record(d.StatusMutex, 20000, i);
      d.pollBus(i * 2000, i);
      d.pollWifi(i * 2000, i);
    }
    done = true;
  });
  while (!done) {
    auto snapshot = d.snapshot();
    auto s = snapshot.samples[d.StatusMutex];
    assert(s.total_us == uint64_t(s.count) * 20000 && s.over_10ms == s.count);
    assert(s.over_50ms == 0 && s.over_100ms == 0);
    const auto& command = snapshot.bus_peak.command;
    if (command.valid) {
      assert(command.seq == uint8_t(command.cmd ^ 0x55));
      assert(command.src == 1 && command.dst == 0x41 && command.network);
    }
    d.reset(123);
  }
  writer.get();
}

static void peak_context() {
  OfeDisplayTransportDiagnostics d;
  using Phase = OfeDisplayTransportDiagnostics::WifiPhase;
  OfeDisplayTransportDiagnostics::WifiState before, after;
  before.phase = Phase::Connected; before.generation = 7; before.wifi = before.socket = true;
  after = before; after.phase = Phase::Proof; after.generation = 8; after.scanning = true;
  d.reset(10);
  d.pollBus(1000, 100, before);
  d.noteCommand(0x53, 0x84, 1, 0x41, true, 120);
  d.pollBus(336818, 436, after);
  auto peak = d.snapshot().bus_peak;
  assert(d.snapshot().samples[d.BusPollGap].max_us == 335818);
  assert(peak.command.valid && peak.command_in_gap && peak.command.cmd == 0x53);
  assert(peak.command.seq == 0x84 && peak.command.src == 1 && peak.command.dst == 0x41);
  assert(peak.command.network && peak.command.at_ms == 120);
  assert(peak.before.phase == Phase::Connected && peak.before.generation == 7);
  assert(peak.after.phase == Phase::Proof && peak.after.generation == 8 && peak.after.scanning);
  // Later commands, state changes, or an equal maximum must not rewrite this peak.
  d.noteCommand(0x13, 0x44, 1, 0x40, false, 450);
  d.pollBus(672636, 772, before);
  peak = d.snapshot().bus_peak;
  assert(peak.command.cmd == 0x53 && peak.after.generation == 8);
  // A larger interval without a new frame explicitly marks the command as stale.
  d.pollBus(1672636, 1772, before);
  peak = d.snapshot().bus_peak;
  assert(!peak.command_in_gap && peak.command.cmd == 0x13 && !peak.command.network);
  d.reset(2000);
  assert(!d.snapshot().bus_peak.command.valid);
  assert(d.snapshot().bus_peak.before.phase == Phase::Unknown);
  d.pollBus(2000000, 2100, after);
  assert(d.snapshot().samples[d.BusPollGap].count == 0);
}

struct Status {
  uint8_t update_target = 0, update_progress = 0;
  bool update_active = false;
  char update_name[8]{};
};
struct Summary { uint8_t value = 0; };
struct Detail { bool valid = false; uint8_t addr = 0; };

template<class GuardFactory> static void contended_wait(GuardFactory guard) {
  std::atomic<bool> entered{false};
  uint32_t wait_us = 0;
  std::future<void> waiter;
  {
    auto held = guard(nullptr);
    waiter = std::async(std::launch::async, [&] {
      entered = true;
      auto acquired = guard(&wait_us);
    });
    while (!entered) std::this_thread::yield();
    assert(waiter.wait_for(std::chrono::milliseconds(20)) == std::future_status::timeout);
  }
  waiter.get();
  assert(wait_us > 0);
}

static void mutex_measurements() {
  using Exchange = OfeDisplayStatusExchange<Status, Summary, 2>;
  Exchange status;
  Exchange::State model{}, gui{};
  assert(status.begin(&model, &gui));
  contended_wait([&](uint32_t* us) { return Exchange::TransportGuard(status, us); });
  OfeDisplayDetailExchange<Detail> detail;
  Detail records[2];
  assert(detail.begin(records));
  contended_wait([&](uint32_t* us) {
    return OfeDisplayDetailExchange<Detail>::TransportGuard(detail, false, us);
  });
}

int main() {
  counters();
  concurrent_reads_and_resets();
  peak_context();
  mutex_measurements();
  displayTransportDiagnostics().reset(100);
  displayTransportDiagnostics().record(OfeDisplayTransportDiagnostics::StatusMutex, 20000, 200);
  serial_cli_print_bus_diagnostics();
  assert(printed.find("window=900 ms") != std::string::npos);
  assert(printed.find("status-mutex: n=1 avg=20.000 ms max=20.000 ms max-age=800 ms >10/50/100ms=1/0/0") != std::string::npos);
  assert(printed.find("wifi-rx-gap: n=0 avg=0.000 ms") != std::string::npos);
  assert(printed.find("BUS PEAK") == std::string::npos);
  using Phase = OfeDisplayTransportDiagnostics::WifiPhase;
  OfeDisplayTransportDiagnostics::WifiState before, after;
  before.phase = Phase::Connected; before.generation = 9;
  after = before; after.phase = Phase::Hello; after.generation = 10;
  displayTransportDiagnostics().pollBus(1000, 100, before);
  displayTransportDiagnostics().noteCommand(0x53, 0xA1, 1, 0x41, true, 110);
  displayTransportDiagnostics().pollBus(336818, 436, after);
  printed.clear();
  serial_cli_print_bus_diagnostics();
  assert(printed.find("CMD=0x53 SEQ=0xA1 SRC=0x01 DST=0x41 via=WLAN age-at-peak=326 ms seen-in-gap=1") != std::string::npos);
  assert(printed.find("poll-start: phase=connected gen=9") != std::string::npos);
  assert(printed.find("next-poll-start: phase=hello gen=10") != std::string::npos);
  assert(printed.find("session-change=1") != std::string::npos);
  assert(std::string(serial_cli_bus_wifi_phase(Phase::WiredHoldoff)) == "wired-holdoff");
  std::cout << "PASS: display transport counters, wrap, reset, concurrent snapshots, mutex waits and frozen peak context\n";
}
