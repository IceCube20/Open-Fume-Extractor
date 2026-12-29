#include "OfeP4TimerDiagnostics.h"
#include "P4TimerSdk.h"
#include <assert.h>
#include <atomic>
#include <stdio.h>
#include <stdlib.h>
#include <thread>
using namespace ofe_p4_timer_diag;

static int fail_step = 0, step = 0, deleted = 0, disabled = 0;
static bool hooks[2] = {};
static esp_freertos_tick_cb_t tick_hooks[2] = {};
static gptimer_alarm_cb_t callback = nullptr;
static uint64_t next_alarm = 0;
static int64_t system_us = 0;
static esp_err_t operation() { return ++step == fail_step ? -7 : 0; }
esp_err_t gptimer_new_timer(const gptimer_config_t* c, gptimer_handle_t* handle) {
  assert(c->resolution_hz == 1000000 && c->clk_src == GPTIMER_CLK_SRC_XTAL && c->intr_priority == 1);
  const auto error = operation();
  if (!error) *handle = reinterpret_cast<void*>(1);
  return error;
}
esp_err_t esp_register_freertos_tick_hook_for_cpu(esp_freertos_tick_cb_t cb, uint32_t core) {
  const auto error = operation();
  if (!error) { hooks[core] = true; tick_hooks[core] = cb; }
  return error;
}
void esp_deregister_freertos_tick_hook_for_cpu(esp_freertos_tick_cb_t cb, uint32_t core) {
  assert(hooks[core] && cb == tick_hooks[core]);
  hooks[core] = false;
}
esp_err_t gptimer_register_event_callbacks(gptimer_handle_t, const gptimer_event_callbacks_t* cb, void*) {
  const auto error = operation();
  if (!error) callback = cb->on_alarm;
  return error;
}
esp_err_t gptimer_set_alarm_action(gptimer_handle_t, const gptimer_alarm_config_t* alarm) {
  assert(!alarm->flags.auto_reload_on_alarm && alarm->reload_count == 0);
  next_alarm = alarm->alarm_count;
  return operation();
}
esp_err_t gptimer_enable(gptimer_handle_t) { return operation(); }
esp_err_t gptimer_start(gptimer_handle_t) { return operation(); }
esp_err_t gptimer_disable(gptimer_handle_t) { ++disabled; return 0; }
esp_err_t gptimer_del_timer(gptimer_handle_t) { ++deleted; return 0; }
int64_t esp_timer_get_time() { return system_us; }

static void checkState() {
  State s;
  s.reset(0x010034, 1, 1000);
  assert(s.sample(50000, 70000, UINT32_MAX - 9, 10, 0).flags == 0);
  const auto normal = s.sample(100000, 120000, 40, 60, 0);
  assert(normal.flags == 0 && normal.delta_ticks[0] == 50 && normal.delta_ticks[1] == 50);
  assert(s.sample(150000, 170000, 40, 110, 0).flags == 0);
  const auto stalled = s.sample(200000, 170000, 40, 160, 0);
  assert((stalled.flags & (Tick0Stalled | ClockSkew)) == (Tick0Stalled | ClockSkew));
  const auto backwards = s.sample(250000, 160000, 90, 210, 0);
  assert((backwards.flags & ClockBackwards) && backwards.max_clock_skew_us == UINT32_MAX);
  const auto pause = s.sample(450001, 360001, 290, 410, 0);
  assert(pause.flags == IrqGap && pause.max_irq_gap_us == 200001 && pause.stalled_us[0] == 0);
  assert(s.sample(500001, 410001, 340, 460, 77).flags == RearmFailed);
  const auto recovered = s.sample(550001, 460001, 390, 510, 0);
  assert(!recovered.flags && recovered.sticky_flags && recovered.fault_sample == 7);
  s.reset(1, 0, 1000);
  assert(s.sample(1ULL << 33, 1LL << 33, 0, 0, 0).samples == 1);
  const auto huge = s.sample((1ULL << 33) + UINT32_MAX + 10ULL, (1LL << 33) + UINT32_MAX + 10LL, 0, 0, 0);
  assert(huge.stalled_us[0] == UINT32_MAX && huge.hardware_hi > 1);
}

static void checkJournal() {
  Journal j{};
  Snapshot out{};
  assert(!read(j, out));
  Snapshot v{};
  v.schema = kSchema;
  v.samples = 10;
  publish(j, 2, v);
  v.samples = 11;
  publish(j, 3, v);
  assert(read(j, out) && out.samples == 11);
  j.slots[1].commit = 0; // interrupted write, previous bank remains valid
  assert(read(j, out) && out.samples == 10);
  j.slots[0].words[4] ^= 1U;
  assert(!read(j, out));
  publish(j, UINT32_MAX, v);
  v.samples = 12;
  publish(j, 2, v);
  assert(read(j, out) && out.samples == 12);
  j = {};
  std::atomic<bool> done{false};
  std::thread writer([&] {
    for (uint32_t n = 1; n <= 20000; ++n) {
      Snapshot x{};
      x.schema = kSchema;
      x.samples = x.firmware = n;
      publish(j, n, x);
    }
    done.store(true);
  });
  do {
    if (read(j, out)) assert(out.samples == out.firmware);
  } while (!done.load());
  writer.join();
  assert(read(j, out) && out.samples == 20000);
}

int main(int argc, char** argv) {
  fail_step = argc > 1 ? atoi(argv[1]) : 0;
  if (!fail_step) { checkState(); checkJournal(); }
  const auto error = begin(0x010034);
#if !OFE_P4_TIMER_DIAGNOSTICS
  assert(!enabled() && error == 0 && step == 0);
#else
  if (fail_step) {
    assert(error == -7 && !enabled() && startError() == -7);
    assert(!hooks[0] && !hooks[1]);
    assert(deleted == (fail_step > 1 ? 1 : 0));
    assert(disabled == (fail_step == 7 ? 1 : 0));
    Snapshot no{};
    assert(!current(no));
  } else {
    assert(error == 0 && enabled() && next_alarm == kPeriodUs);
    for (uint64_t t = kPeriodUs; t <= 4 * kPeriodUs; t += kPeriodUs) {
      for (int n = 0; n < 50; ++n) { tick_hooks[0](); tick_hooks[1](); }
      gptimer_alarm_event_data_t event{t, t};
      system_us = int64_t(t) + 700000;
      assert(!callback(reinterpret_cast<void*>(1), &event, nullptr));
      assert(next_alarm == t + kPeriodUs);
    }
    Snapshot live{};
    assert(current(live) && live.samples == 4 && !live.flags && live.irq_core == 1);
    assert(!previous(live));
    requestReset();
    gptimer_alarm_event_data_t event{500000, 250000};
    system_us = 1200000;
    callback(reinterpret_cast<void*>(1), &event, nullptr);
    assert(current(live) && live.samples == 1 && live.flags == 0);
    fail_step = step + 1; // runtime rearm failure must be retained, not abort
    event.count_value += kPeriodUs;
    system_us += kPeriodUs;
    callback(reinterpret_cast<void*>(1), &event, nullptr);
    assert(current(live) && (live.flags & RearmFailed) && live.rearm_error == uint32_t(-7));
  }
#endif
  puts("PASS: P4 timer diagnostics state/journal/runtime");
}
