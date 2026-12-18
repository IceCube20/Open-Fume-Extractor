#pragma once
#include "FreeRTOS.h"
struct StaticSemaphore_t { bool pending = false, waiting = false; };
using SemaphoreHandle_t = StaticSemaphore_t*;
SemaphoreHandle_t xSemaphoreCreateBinaryStatic(StaticSemaphore_t*);
BaseType_t xSemaphoreGiveFromISR(SemaphoreHandle_t, BaseType_t*);
BaseType_t xSemaphoreTake(SemaphoreHandle_t, TickType_t);
