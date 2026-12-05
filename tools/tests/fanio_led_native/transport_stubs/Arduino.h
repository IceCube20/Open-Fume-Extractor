#pragma once
#include <cassert>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <vector>
#include <atomic>
inline uint32_t testNow=1000;
inline bool failHeap=false,failBus=false,failDevice=false,failTask=false,busOwned=false;
inline unsigned allocations=0,devices=0,transfers=0,taskCreates=0,failTransfers=0;
inline std::vector<uint8_t> lastWire;
inline int pinModes[40]{},pinLevels[40]{};
constexpr int LOW=0,OUTPUT=1,INPUT_PULLDOWN=2;
inline uint32_t millis(){return testNow;}
inline void digitalWrite(int pin,int value){assert(pin>=0&&pin<40);pinLevels[pin]=value;}
inline void pinMode(int pin,int value){assert(pin>=0&&pin<40);pinModes[pin]=value;}
#define log_e(...) ((void)0)
using BaseType_t=int;
using TaskHandle_t=void*;
struct TestMutex{bool locked=false;};
using SemaphoreHandle_t=TestMutex*;
constexpr uint32_t portMAX_DELAY=0xFFFFFFFF;
constexpr int pdTRUE=1,pdPASS=1;
#define pdMS_TO_TICKS(ms) (ms)
inline BaseType_t xPortGetCoreID(){return 1;}
inline void vTaskDelay(uint32_t){}
inline int xTaskCreatePinnedToCore(void(*)(void*),const char*,uint32_t,void*,int,TaskHandle_t* task,int){
  ++taskCreates;if(failTask)return 0;*task=reinterpret_cast<void*>(1);return pdPASS;
}
inline SemaphoreHandle_t xSemaphoreCreateMutex(){static TestMutex locks[16];static unsigned n=0;return &locks[n++];}
inline int xSemaphoreTake(SemaphoreHandle_t mutex,uint32_t){if(mutex->locked)return 0;mutex->locked=true;return pdTRUE;}
inline void xSemaphoreGive(SemaphoreHandle_t mutex){assert(mutex->locked);mutex->locked=false;}
