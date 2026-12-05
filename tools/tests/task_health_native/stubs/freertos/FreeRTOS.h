#pragma once
#include <stdint.h>
using UBaseType_t = unsigned;
using BaseType_t = int;
using StackType_t = uint8_t;
using TaskHandle_t = void*;
using portMUX_TYPE = int;
#define portMUX_INITIALIZER_UNLOCKED 0
#define configUSE_TRACE_FACILITY 1
#define configMAX_TASK_NAME_LEN 16
#define configNUMBER_OF_CORES 2
#define configUSE_TIMERS 1
#define INCLUDE_xTimerGetTimerDaemonTaskHandle 1
#define configTASKLIST_INCLUDE_COREID 1
#define pdFALSE 0
#define pdPASS 1
#define pdMS_TO_TICKS(x) (x)
void enterCritical(int*);
void exitCritical(int*);
#define portENTER_CRITICAL(x) enterCritical(x)
#define portEXIT_CRITICAL(x) exitCritical(x)
