#pragma once
#include "FreeRTOS.h"
TaskHandle_t xTaskGetCurrentTaskHandle();
BaseType_t xPortGetCoreID();
void vTaskDelay(uint32_t);
BaseType_t xTaskCreatePinnedToCore(TaskFunction_t,const char*,uint32_t,void*,int,TaskHandle_t*,int);
