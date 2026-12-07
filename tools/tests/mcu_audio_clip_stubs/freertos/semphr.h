#pragma once
#include <cassert>
struct FakeSemaphore { bool available = false; };
using SemaphoreHandle_t = FakeSemaphore*;
constexpr int pdTRUE = 1;
inline SemaphoreHandle_t xSemaphoreCreateBinary() { return new FakeSemaphore; }
inline int xSemaphoreTake(SemaphoreHandle_t semaphore, unsigned timeout) {
  assert(timeout == 0);
  if (!semaphore || !semaphore->available) return 0;
  semaphore->available = false; return 1;
}
inline int xSemaphoreGive(SemaphoreHandle_t semaphore) {
  if (semaphore->available) return 0;
  semaphore->available = true; return 1;
}
