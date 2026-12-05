#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <iostream>
using boolean=bool;
struct Semaphore {bool held=false;};
using SemaphoreHandle_t=Semaphore*;
static Semaphore semaphore;
constexpr int pdTRUE=1,portTICK_PERIOD_MS=1,RMT_TX_MODE=1,RMT_MEM_NUM_BLOCKS_1=1,RMT_WAIT_FOR_EVER=-1;
static bool allocation_ok=true,init_ok=true;
static unsigned gives, takes, writes, inits;
static SemaphoreHandle_t xSemaphoreCreateMutex() {return &semaphore;}
static int xSemaphoreTake(SemaphoreHandle_t s,int) {
  if(s->held)return 0;s->held=true;++takes;return pdTRUE;
}
static void xSemaphoreGive(SemaphoreHandle_t s) {assert(s->held);s->held=false;++gives;}
struct rmt_data_t {uint32_t level0,duration0,level1,duration1;};
static bool rmtInit(uint8_t,int,int,int) {++inits;return init_ok;}
static void rmtDeinit(int) {}
static void rmtWrite(uint8_t,const rmt_data_t*,uint32_t,int) {assert(semaphore.held);++writes;}
static void* fake_malloc(size_t n) {return allocation_ok?std::malloc(n):nullptr;}
static void fake_free(void* p) {std::free(p);}
#define log_e(...) ((void)0)
#define malloc fake_malloc
#define free fake_free
#include "neopixel.inc.h"
#undef malloc
#undef free

int main() {
  espInit();uint8_t pixels[8]{};
  allocation_ok=false;espShow(4,pixels,8,true);
  assert(!semaphore.held&&!inits&&!writes&&gives==takes);
  allocation_ok=true;init_ok=false;espShow(4,pixels,8,true);
#if EXPECT_FIXED
  assert(!semaphore.held&&gives==takes&&!writes);
  init_ok=true;espShow(4,pixels,8,true);
  assert(writes==1&&!semaphore.held&&gives==takes);
  init_ok=false;espShow(5,pixels,8,true);
  assert(!semaphore.held&&gives==takes&&writes==1);
  init_ok=true;espShow(5,pixels,8,true);assert(writes==2&&!semaphore.held);
  espShow(5,pixels,0,true);assert(!semaphore.held&&gives==takes);
  std::cout<<"PASS: corrected installed NeoPixel path releases mutex after allocation/init/pin-switch failure and allows retry\n";
#else
  assert(semaphore.held&&takes==gives+1&&!writes);
  init_ok=true;espShow(4,pixels,8,true);assert(!writes);
  std::cout<<"PASS: unpatched installed source reproduces retained-mutex failure\n";
#endif
}
