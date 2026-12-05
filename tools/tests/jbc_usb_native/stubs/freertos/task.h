#pragma once
#include <stdint.h>
using TickType_t = uint32_t;
using BaseType_t = int;
using TaskHandle_t = void*;
using TaskFunction_t = void (*)(void*);
constexpr int pdPASS = 1;
constexpr int pdTRUE = 1;
constexpr TickType_t portMAX_DELAY = UINT32_MAX;
#define pdMS_TO_TICKS(ms) ((TickType_t)(ms))
TickType_t xTaskGetTickCount();
void vTaskDelay(TickType_t);
BaseType_t xTaskCreatePinnedToCore(TaskFunction_t, const char*, uint32_t, void*, int, TaskHandle_t*, int);
void vTaskDelete(TaskHandle_t);
void xTaskNotifyGive(TaskHandle_t);
uint32_t ulTaskNotifyTake(int, TickType_t);
