#pragma once
#include <cstdint>
#define portNUM_PROCESSORS 2
using BaseType_t=int;
using TaskHandle_t=void*;
using SemaphoreHandle_t=void*;
using TaskFunction_t=void(*)(void*);
constexpr int pdTRUE=1,pdPASS=1;
constexpr uint32_t portMAX_DELAY=UINT32_MAX;
