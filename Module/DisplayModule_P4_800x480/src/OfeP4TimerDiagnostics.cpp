#include "OfeP4TimerDiagnostics.h"
#if OFE_P4_TIMER_DIAGNOSTICS
#include <driver/gptimer.h>
#include <esp_attr.h>
#include <esp_freertos_hooks.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace ofe_p4_timer_diag {
static_assert(__atomic_always_lock_free(sizeof(uint32_t), nullptr), "P4 diagnostic words must be lock-free");
// Included explicitly in a core dump, even when general DRAM capture is off.
// No constructor: boot must validate the old record before overwriting it.
static COREDUMP_NOINIT_ATTR Journal retained;
static DRAM_ATTR State state;
static DRAM_ATTR uint32_t tick_count[2];
static DRAM_ATTR uint32_t reset_requested;
static DRAM_ATTR uint32_t have_current;
static Snapshot previous_boot;
static bool have_previous = false;
static bool running = false;
static bool attempted = false;
static int32_t start_error = 0;
static uint32_t firmware_tag = 0;
static uint32_t irq_core = 0;
static uint32_t sequence = 0;
static gptimer_handle_t timer = nullptr;

static void IRAM_ATTR tick0() {
  __atomic_store_n(&tick_count[0], __atomic_load_n(&tick_count[0], __ATOMIC_RELAXED) + 1U, __ATOMIC_RELAXED);
}
static void IRAM_ATTR tick1() {
  __atomic_store_n(&tick_count[1], __atomic_load_n(&tick_count[1], __ATOMIC_RELAXED) + 1U, __ATOMIC_RELAXED);
}

static bool onAlarm(gptimer_handle_t handle, const gptimer_alarm_event_data_t* event, void*) {
  // The GPTimer count never reloads. Rearm against its own clock, not SYSTIMER;
  // a delayed ISR skips missed samples rather than firing a catch-up burst.
  const int64_t system = esp_timer_get_time();
  gptimer_alarm_config_t alarm{};
  alarm.alarm_count = event->count_value + kPeriodUs;
  const esp_err_t error = gptimer_set_alarm_action(handle, &alarm);
  if (__atomic_exchange_n(&reset_requested, 0U, __ATOMIC_RELAXED))
    state.reset(firmware_tag, irq_core, configTICK_RATE_HZ);
  const auto& sample = state.sample(event->count_value, system,
    __atomic_load_n(&tick_count[0], __ATOMIC_RELAXED),
    __atomic_load_n(&tick_count[1], __ATOMIC_RELAXED), uint32_t(error));
  if (++sequence == 0) ++sequence;
  publish(retained, sequence, sample);
  __atomic_store_n(&have_current, 1U, __ATOMIC_RELEASE);
  return false;
}

int32_t begin(uint32_t firmware) {
  if (attempted) return start_error;
  attempted = true;
  have_previous = read(retained, previous_boot);
  // Start a new journal generation; previous_boot is immutable for this boot.
  __atomic_store_n(&retained.slots[0].commit, 0U, __ATOMIC_RELAXED);
  __atomic_store_n(&retained.slots[1].commit, 0U, __ATOMIC_RELAXED);
  firmware_tag = firmware;
  irq_core = uint32_t(xPortGetCoreID());
  state.reset(firmware, irq_core, configTICK_RATE_HZ);

  bool hook0 = false, hook1 = false, timer_enabled = false;
  gptimer_config_t config{};
  config.clk_src = GPTIMER_CLK_SRC_XTAL;
  config.direction = GPTIMER_COUNT_UP;
  config.resolution_hz = 1000000;
  config.intr_priority = 1;
  esp_err_t error = gptimer_new_timer(&config, &timer);
  if (error == ESP_OK) {
    error = esp_register_freertos_tick_hook_for_cpu(tick0, 0);
    hook0 = error == ESP_OK;
  }
  if (error == ESP_OK) {
    error = esp_register_freertos_tick_hook_for_cpu(tick1, 1);
    hook1 = error == ESP_OK;
  }
  if (error == ESP_OK) {
    gptimer_event_callbacks_t callbacks{};
    callbacks.on_alarm = onAlarm;
    error = gptimer_register_event_callbacks(timer, &callbacks, nullptr);
  }
  if (error == ESP_OK) {
    gptimer_alarm_config_t alarm{};
    alarm.alarm_count = kPeriodUs;
    error = gptimer_set_alarm_action(timer, &alarm);
  }
  if (error == ESP_OK) {
    error = gptimer_enable(timer);
    timer_enabled = error == ESP_OK;
  }
  if (error == ESP_OK) error = gptimer_start(timer);
  if (error != ESP_OK) {
    if (timer_enabled) gptimer_disable(timer);
    if (timer) { gptimer_del_timer(timer); timer = nullptr; }
    if (hook1) esp_deregister_freertos_tick_hook_for_cpu(tick1, 1);
    if (hook0) esp_deregister_freertos_tick_hook_for_cpu(tick0, 0);
  }
  running = error == ESP_OK;
  start_error = error;
  return error;
}

bool current(Snapshot& sample) {
  return __atomic_load_n(&have_current, __ATOMIC_ACQUIRE) && read(retained, sample);
}
bool previous(Snapshot& sample) {
  if (!have_previous) return false;
  sample = previous_boot;
  return true;
}
void requestReset() { __atomic_store_n(&reset_requested, 1U, __ATOMIC_RELAXED); }
bool enabled() { return running; }
int32_t startError() { return start_error; }
} // namespace ofe_p4_timer_diag
#else
namespace ofe_p4_timer_diag {
int32_t begin(uint32_t) { return 0; }
bool current(Snapshot&) { return false; }
bool previous(Snapshot&) { return false; }
void requestReset() {}
bool enabled() { return false; }
int32_t startError() { return 0; }
}
#endif
