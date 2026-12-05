#pragma once
#include "FreeRTOS.h"
enum eTaskState { eRunning, eReady, eBlocked, eSuspended, eDeleted, eInvalid };
struct TaskStatus_t {
  TaskHandle_t xHandle{}; const char* pcTaskName{}; UBaseType_t xTaskNumber{};
  eTaskState eCurrentState{}; UBaseType_t uxCurrentPriority{};
  StackType_t* pxStackBase{}; unsigned usStackHighWaterMark{}; int xCoreID{};
};
void vTaskGetInfo(TaskHandle_t, TaskStatus_t*, BaseType_t, eTaskState);
UBaseType_t uxTaskGetSystemState(TaskStatus_t*, UBaseType_t, void*);
void vTaskDelay(unsigned);
BaseType_t xTaskCreatePinnedToCore(void (*)(void*), const char*, unsigned, void*, unsigned, TaskHandle_t*, int);
