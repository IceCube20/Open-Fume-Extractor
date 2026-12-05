#pragma once
#include "CrashDiagnosticsConfig.h"

#if OFE_CRASH_DIAGNOSTICS_ENABLE
#include "TaskHealthPolicy.h"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace ofe_task_health {
struct RegisteredNames { portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED; Names names; };
inline RegisteredNames& registeredNames() { static RegisteredNames state; return state; }

inline void registerCurrent() {
#if configUSE_TRACE_FACILITY == 1
  TaskStatus_t info{};
  vTaskGetInfo(nullptr, &info, pdFALSE, eInvalid);
  auto& state = registeredNames();
  // This task is alive while copying its own name; snapshots must not dereference
  // another task's pcTaskName after that task may have been deleted.
  portENTER_CRITICAL(&state.mux);
  state.names.add(reinterpret_cast<uintptr_t>(info.xHandle), uint32_t(info.xTaskNumber),
                  info.pcTaskName, configMAX_TASK_NAME_LEN);
  portEXIT_CRITICAL(&state.mux);
#endif
}

inline bool registeredName(uintptr_t handle, uint32_t id, char* name) {
  auto& state = registeredNames();
  portENTER_CRITICAL(&state.mux);
  const bool found = state.names.get(handle, id, name);
  portEXIT_CRITICAL(&state.mux);
  return found;
}
}  // namespace ofe_task_health
#else
namespace ofe_task_health { inline void registerCurrent() {} }
#endif
