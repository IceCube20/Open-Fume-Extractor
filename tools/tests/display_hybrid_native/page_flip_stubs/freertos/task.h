#pragma once
#include "FreeRTOS.h"
TickType_t xTaskGetTickCount();
void vTaskDelay(TickType_t ticks);
