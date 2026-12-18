#pragma once
#include "P4EventTrial.h"
#include "P4NoopEventPolicy.h"

namespace ofe_p4_events {
static std::atomic<TaskHandle_t> gui_owner{nullptr};
static std::atomic<bool> selected{false}, recording{false};
static Stats counts{};

void bindGui() {
  if (!gui_owner.load(std::memory_order_relaxed)) {
    gui_owner.store(xTaskGetCurrentTaskHandle(), std::memory_order_release);
  }
}
bool enabled() { return selected.load(std::memory_order_relaxed); }
void select(bool value) { selected.store(value, std::memory_order_relaxed); }
void reset() { recording.store(false, std::memory_order_relaxed); counts = {}; }
void begin() { counts = {}; recording.store(true, std::memory_order_relaxed); }
void end() { recording.store(false, std::memory_order_relaxed); }
Stats stats() { return counts; }
}

extern "C" lv_result_t __real_lv_obj_send_event(lv_obj_t*, lv_event_code_t, void*);
extern "C" lv_result_t __wrap_lv_obj_send_event(lv_obj_t* obj, lv_event_code_t event, void* parameter) {
  ofe_p4_timing::Scope scope(ofe_p4_timing::recorder(), ofe_p4_timing::Kind::Events);
  using namespace ofe_p4_events;
  const bool measure = recording.load(std::memory_order_relaxed);
  const bool eligible_code = candidate(event);
  const bool wanted = eligible_code && enabled();
  if (measure || wanted) {
    const TaskHandle_t owner = gui_owner.load(std::memory_order_acquire);
    if (owner && owner == xTaskGetCurrentTaskHandle()) {
      const bool skip = wanted && noOp(obj, event, parameter);
      if (measure) {
        if (eligible_code) ++counts.examined;
        if (skip) ++counts.skipped;
        else ++counts.forwarded;
      }
      if (skip) return LV_RESULT_OK;
    }
  }
  return __real_lv_obj_send_event(obj, event, parameter);
}
static_assert(std::is_same<decltype(&lv_obj_send_event), decltype(&__wrap_lv_obj_send_event)>::value,
              "LVGL event ABI changed");
