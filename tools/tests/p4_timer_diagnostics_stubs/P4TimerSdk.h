#pragma once
#include <stdint.h>
using esp_err_t = int32_t;
constexpr esp_err_t ESP_OK = 0;
using gptimer_handle_t = void*;
constexpr int GPTIMER_CLK_SRC_XTAL = 1, GPTIMER_COUNT_UP = 1;
struct gptimer_config_t { int clk_src, direction; uint32_t resolution_hz; int intr_priority; };
struct gptimer_alarm_config_t {
  uint64_t alarm_count = 0, reload_count = 0;
  struct { uint32_t auto_reload_on_alarm = 0; } flags;
};
struct gptimer_alarm_event_data_t { uint64_t count_value, alarm_value; };
using gptimer_alarm_cb_t = bool (*)(gptimer_handle_t, const gptimer_alarm_event_data_t*, void*);
struct gptimer_event_callbacks_t { gptimer_alarm_cb_t on_alarm; };
esp_err_t gptimer_new_timer(const gptimer_config_t*, gptimer_handle_t*);
esp_err_t gptimer_register_event_callbacks(gptimer_handle_t, const gptimer_event_callbacks_t*, void*);
esp_err_t gptimer_set_alarm_action(gptimer_handle_t, const gptimer_alarm_config_t*);
esp_err_t gptimer_enable(gptimer_handle_t);
esp_err_t gptimer_start(gptimer_handle_t);
esp_err_t gptimer_disable(gptimer_handle_t);
esp_err_t gptimer_del_timer(gptimer_handle_t);
using esp_freertos_tick_cb_t = void (*)();
esp_err_t esp_register_freertos_tick_hook_for_cpu(esp_freertos_tick_cb_t, uint32_t);
void esp_deregister_freertos_tick_hook_for_cpu(esp_freertos_tick_cb_t, uint32_t);
int64_t esp_timer_get_time();
inline int xPortGetCoreID() { return 1; }
#define configTICK_RATE_HZ 1000
#define COREDUMP_NOINIT_ATTR
#define DRAM_ATTR
#define IRAM_ATTR
