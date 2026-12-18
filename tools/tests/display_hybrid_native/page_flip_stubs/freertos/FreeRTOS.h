#pragma once
#include <stdint.h>
#include <cstdarg>
using TickType_t = uint32_t;
using BaseType_t = int;
#define pdFALSE 0
#define pdTRUE 1
#define configSUPPORT_STATIC_ALLOCATION 1
using portMUX_TYPE = int;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(p) ((void)(p))
#define portEXIT_CRITICAL(p) ((void)(p))
#define portENTER_CRITICAL_ISR(p) ((void)(p))
#define portEXIT_CRITICAL_ISR(p) ((void)(p))
#define pdMS_TO_TICKS(n) (n)
struct FakeSerial { void printf(const char*, ...) {} };
extern FakeSerial Serial;
uint32_t micros();
