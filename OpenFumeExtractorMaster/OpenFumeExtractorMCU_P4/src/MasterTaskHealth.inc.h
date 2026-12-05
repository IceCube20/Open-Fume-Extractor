#pragma once
#include "TaskHealthDiagnostics.h"

#if OFE_CRASH_DIAGNOSTICS_ENABLE
#include <freertos/timers.h>

static TaskHandle_t crash_diag_task_handle = nullptr;
static ofe_task_health::Warnings crash_diag_warnings;
#if configUSE_TRACE_FACILITY == 1
static TaskStatus_t crash_diag_tasks[ofe_task_health::CAPACITY];
#endif

static void crash_diag_task(void*) {
  using namespace ofe_task_health;
  registerCurrent();
  uint32_t reportAt = millis(), heapAt = reportAt;
  bool first = true;
  for (;;) {
    const uint32_t now = millis();
    const bool report = first || due(now, reportAt, REPORT_MS);
    char context[112]; heap_diag_context_string(context, sizeof(context));
    if (report) {
      Serial.printf("[CRASH DIAG] uptime=%lu current=%s\n", (unsigned long)now, context);
      char last[3][36];
      portENTER_CRITICAL(&heap_diag_mux);
      memcpy(last, crash_diag_last_context, sizeof(last));
      portEXIT_CRITICAL(&heap_diag_mux);
      Serial.printf("[CRASH CONTEXT] loop=%s web=%s mqtt=%s\n", last[0], last[1], last[2]);
    }
#if configUSE_TRACE_FACILITY == 1
    const uint32_t started = micros();
    const UBaseType_t count = uxTaskGetSystemState(crash_diag_tasks, CAPACITY, nullptr);
    const uint32_t elapsed = uint32_t(micros() - started);
    if (!count) Serial.printf("[STACK DIAG] snapshot unavailable; capacity=%u (no task data consumed)\n", unsigned(CAPACITY));
    else {
      crash_diag_warnings.begin();
      for (UBaseType_t i = 0; i < count && i < CAPACITY; ++i) {
        const TaskStatus_t& task = crash_diag_tasks[i];
        const uintptr_t handle = reinterpret_cast<uintptr_t>(task.xHandle);
        const uint32_t id = uint32_t(task.xTaskNumber);
        const uint32_t freeBytes = uint32_t(task.usStackHighWaterMark) * sizeof(StackType_t);
        const bool warning = crash_diag_warnings.observe(handle, id, freeBytes);
        if (!report && !warning) continue;
        char name[NAME_BYTES];
        if (!registeredName(handle, id, name)) {
          const char* stable = "<system>";
          for (BaseType_t core = 0; core < configNUMBER_OF_CORES; ++core)
            if (task.xHandle == cpu_idle_handle_for_core(core)) stable = core ? "IDLE1" : "IDLE0";
#if configUSE_TIMERS == 1 && INCLUDE_xTimerGetTimerDaemonTaskHandle == 1
          if (task.xHandle == xTimerGetTimerDaemonTaskHandle()) stable = "Tmr Svc";
#endif
          copyName(name, stable, NAME_BYTES);
        }
        int core = -1;
#if configTASKLIST_INCLUDE_COREID == 1
        if (task.xCoreID >= 0 && task.xCoreID < configNUMBER_OF_CORES) core = int(task.xCoreID);
#endif
        Serial.printf("[STACK %s] id=%lu task=%s tcb=0x%08lX base=0x%08lX core=%d priority=%u state=%u min-free=%lu B\n",
          warning ? (freeBytes <= CRITICAL_BYTES ? "CRIT" : "WARN") : "DIAG",
          (unsigned long)id, name, (unsigned long)handle,
          (unsigned long)reinterpret_cast<uintptr_t>(task.pxStackBase), core,
          unsigned(task.uxCurrentPriority), unsigned(task.eCurrentState), (unsigned long)freeBytes);
        if (warning && !report) Serial.printf("[CRASH CONTEXT] current=%s\n", context);
      }
      crash_diag_warnings.finish();
      if (report) Serial.printf("[STACK DIAG] tasks=%u snapshot-us=%lu\n", unsigned(count), (unsigned long)elapsed);
    }
#else
    if (report) Serial.println(F("[STACK DIAG] unavailable: SDK trace facility disabled"));
#endif
    if (due(now, heapAt, HEAP_MS)) {
      const uint32_t heapStarted = micros();
      const bool intact = heap_caps_check_integrity_all(false);
      const uint32_t heapElapsed = uint32_t(micros() - heapStarted);
      heapAt = millis();
      if (!intact) {
        Serial.printf("[HEAP CHECK] ok=0 elapsed-us=%lu\n", (unsigned long)heapElapsed);
        Serial.println(F("[CRASH DIAG] heap corruption detected; capture this log. Diagnostic probing stopped."));
        for (;;) vTaskDelay(pdMS_TO_TICKS(1000));
      }
      Serial.printf("[HEAP CHECK] ok=1 elapsed-us=%lu free-internal=%lu largest=%lu\n",
        (unsigned long)heapElapsed,
        (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
        (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    }
    if (report) reportAt = now;
    first = false;
    vTaskDelay(pdMS_TO_TICKS(SAMPLE_MS));
  }
}

static void crash_diag_start() {
  ofe_task_health::registerCurrent();
  if (crash_diag_task_handle) return;
  Serial.println(F("OFE_CRASH_DIAG:v1;sample-ms=5000;heap-ms=30000;tasks=64;"));
  if (xTaskCreatePinnedToCore(crash_diag_task, "crash-diag", 6144, nullptr, 1, &crash_diag_task_handle, 1) != pdPASS)
    Serial.println(F("[CRASH DIAG] task allocation failed; diagnostics NOT running"));
}
static inline void crash_diag_loop_context(const char* label) { heap_diag_set_context(HEAP_DIAG_CTX_LOOP, label); }
#else
static inline void crash_diag_start() {}
static inline void crash_diag_loop_context(const char*) {}
#endif
