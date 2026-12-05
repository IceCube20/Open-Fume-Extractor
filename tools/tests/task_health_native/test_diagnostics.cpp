#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "TaskHealthDiagnostics.h"
#if OFE_CRASH_DIAGNOSTICS_ENABLE
unsigned nowMs = 0, lockDepth = 0, sleeps = 0, stopAfter = 0, snapshots = 0, heapChecks = 0, creates = 0;
bool overflow = false, heapIntact = true, createOk = true;
struct Stop {};
std::string output;
void enterCritical(int*) { assert(!lockDepth); ++lockDepth; }
void exitCritical(int*) { assert(lockDepth == 1); --lockDepth; }
unsigned millis() { return nowMs; }
unsigned micros() { return nowMs * 1000; }
TaskHandle_t pointer(uintptr_t value) { return reinterpret_cast<TaskHandle_t>(value); }
TaskStatus_t current;
std::vector<TaskStatus_t> tasks;
void vTaskGetInfo(TaskHandle_t handle, TaskStatus_t* out, BaseType_t scan, eTaskState) {
  assert(!lockDepth && !handle && scan == pdFALSE); *out = current;
}
UBaseType_t uxTaskGetSystemState(TaskStatus_t* out, UBaseType_t capacity, void*) {
  assert(!lockDepth && capacity == ofe_task_health::CAPACITY); ++snapshots;
  if (overflow) return 0;
  assert(tasks.size() <= capacity);
  for (size_t i = 0; i < tasks.size(); ++i) out[i] = tasks[i];
  return unsigned(tasks.size());
}
void vTaskDelay(unsigned ticks) {
  assert(!lockDepth); nowMs += ticks;
  if (++sleeps >= stopAfter) throw Stop{};
}
BaseType_t xTaskCreatePinnedToCore(void (*)(void*), const char* name, unsigned stack, void*, unsigned priority, TaskHandle_t* handle, int core) {
  assert(!strcmp(name, "crash-diag") && stack == 6144 && priority == 1 && core == 1); ++creates;
  if (createOk) *handle = pointer(55);
  return createOk ? pdPASS : 0;
}
TaskHandle_t cpu_idle_handle_for_core(BaseType_t core) { return pointer(100 + core); }
TaskHandle_t xTimerGetTimerDaemonTaskHandle() { return pointer(200); }
bool heap_caps_check_integrity_all(bool print) { assert(!lockDepth && !print); ++heapChecks; return heapIntact; }
unsigned heap_caps_get_free_size(unsigned) { assert(!lockDepth && heapIntact); return 123456; }
unsigned heap_caps_get_largest_free_block(unsigned) { assert(!lockDepth && heapIntact); return 99999; }
constexpr unsigned MALLOC_CAP_INTERNAL = 1, MALLOC_CAP_8BIT = 2;
#define F(x) x
struct SerialFake {
  void printf(const char* format, ...) {
    assert(!lockDepth); char buffer[512]; va_list args; va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args); va_end(args); output += buffer;
  }
  void println(const char* line) { assert(!lockDepth); output += line; output += '\n'; }
} Serial;
int heap_diag_mux;
char crash_diag_last_context[3][36] = {"scheduler", "http_service", "publish_state"};
void heap_diag_context_string(char* out, size_t capacity) { snprintf(out, capacity, "%s", "loop:scheduler"); }
constexpr unsigned HEAP_DIAG_CTX_LOOP = 0;
void heap_diag_set_context(unsigned slot, const char*) { assert(slot == HEAP_DIAG_CTX_LOOP); }
#endif
#include "MasterTaskHealth.inc.h"
int main() {
#if OFE_CRASH_DIAGNOSTICS_ENABLE
  current.xHandle = pointer(1); current.xTaskNumber = 12; current.pcTaskName = "mqtt-send";
  current.pxStackBase = reinterpret_cast<StackType_t*>(4096); current.usStackHighWaterMark = 200;
  ofe_task_health::registerCurrent();
  // Snapshot names are deliberately invalid. Only self-registered copied labels
  // or stable aliases may be used, never these potentially deleted TCB pointers.
  auto own = current; own.pcTaskName = reinterpret_cast<const char*>(1);
  auto sdk = own; sdk.xHandle = pointer(2); sdk.xTaskNumber = 13; sdk.usStackHighWaterMark = 3000;
  auto idle = sdk; idle.xHandle = pointer(100); idle.xTaskNumber = 14;
  auto timer = sdk; timer.xHandle = pointer(200); timer.xTaskNumber = 15;
  tasks = {own, sdk, idle, timer};
  stopAfter = 8;
  try { crash_diag_task(nullptr); } catch (const Stop&) {}
  assert(snapshots == 8 && heapChecks == 1);
  assert(output.find("task=mqtt-send") != std::string::npos);
  assert(output.find("task=<system>") != std::string::npos);
  assert(output.find("task=IDLE0") != std::string::npos && output.find("task=Tmr Svc") != std::string::npos);
  assert(output.find("[STACK CRIT]") != std::string::npos && output.find("min-free=200 B") != std::string::npos);
  assert(output.find("[HEAP CHECK] ok=1") != std::string::npos && output.find("mqtt=publish_state") != std::string::npos);
  overflow = true; nowMs = 0; sleeps = 0; stopAfter = 1; output.clear();
  try { crash_diag_task(nullptr); } catch (const Stop&) {}
  assert(output.find("no task data consumed") != std::string::npos);
  overflow = false; heapIntact = false; nowMs = 0; sleeps = 0; stopAfter = 10; snapshots = heapChecks = 0; output.clear();
  try { crash_diag_task(nullptr); } catch (const Stop&) {}
  assert(heapChecks == 1 && snapshots == 7);
  assert(output.find("Diagnostic probing stopped") != std::string::npos);
  crash_diag_task_handle = nullptr; createOk = false; output.clear(); crash_diag_start();
  assert(!crash_diag_task_handle && output.find("NOT running") != std::string::npos);
  createOk = true; crash_diag_start(); const auto created = creates; crash_diag_start(); assert(creates == created);
  puts("PASS: production task diagnostics: copied names, poisoned snapshot names, IDs, stack bytes, timing, bounds, heap-failure stop, allocation failure");
#else
  ofe_task_health::registerCurrent(); crash_diag_start(); crash_diag_loop_context("ignored");
  puts("PASS: crash diagnostics disabled without FreeRTOS/heap/Serial dependencies");
#endif
}
