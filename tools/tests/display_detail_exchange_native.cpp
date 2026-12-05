#include <cassert>
#include <cstring>
#include <future>
#include <iostream>
#include <mutex>
#include <thread>
#include "OfeDisplayDetailExchange.h"

static bool fail_mutex;
TaskHandle_t xTaskGetCurrentTaskHandle() {static thread_local int identity;return &identity;}
SemaphoreHandle_t xSemaphoreCreateMutex() {return fail_mutex?nullptr:new std::mutex;}
int xSemaphoreTake(SemaphoreHandle_t p,uint32_t timeout) {
  auto& m=*static_cast<std::mutex*>(p);
  if(!timeout)return m.try_lock()?pdTRUE:0;
  m.lock();return pdTRUE;
}
void xSemaphoreGive(SemaphoreHandle_t p) {static_cast<std::mutex*>(p)->unlock();}
struct DisplayModuleDetail {
  bool valid=false;uint8_t addr=0,type=0;uint32_t caps=0;
  char name[64]{};uint8_t values[8192]{};
};
struct Summary {bool valid;uint8_t addr,type;uint32_t caps;char name[64];};
constexpr unsigned DISPLAY_MODULE_CAPACITY=3;
static Summary module_summaries[3]={{true,0x10,1,123,"A"},{true,0x20,3,456,"B"},{false,0,0,0,""}};
static DisplayModuleDetail records[2];
static OfeDisplayDetailExchange<DisplayModuleDetail> detail_exchange;
#define selected_module (*detail_exchange.selected())
#include "detail_navigation.inc.h"

static void fill(uint8_t addr,uint8_t value) {
  assert(detail_exchange.selected()==records);
  records[0].valid=true;records[0].addr=addr;
  memset(records[0].values,value,sizeof(records[0].values));
}
int main() {
  OfeDisplayDetailExchange<DisplayModuleDetail> failed;
  assert(!failed.begin(nullptr));fail_mutex=true;assert(!failed.begin(records));
  fail_mutex=false;assert(failed.begin(records));
  assert(detail_exchange.begin(records));assert(!detail_exchange.tryPull());
  assert(detail_exchange.selected()==records+1);
  lv_open_module_summary(2);assert(records[1].addr==0);
  lv_open_module_summary(0);assert(records[1].addr==0x10&&!records[1].valid&&records[1].caps==123);
  {OfeDisplayDetailExchange<DisplayModuleDetail>::TransportGuard guard(detail_exchange,true);fill(0x10,7);}
  assert(detail_exchange.tryPull());assert(records[1].valid&&records[1].values[8191]==7);
  assert(!detail_exchange.tryPull());
  // An older frame remains in transport while GUI switches to another module.
  std::atomic<bool> writing{false},release{false};
  auto old=std::async(std::launch::async,[&]{
    OfeDisplayDetailExchange<DisplayModuleDetail>::TransportGuard guard(detail_exchange,true);
    writing=true;while(!release.load())std::this_thread::yield();fill(0x10,9);
  });
  while(!writing.load())std::this_thread::yield();
  lv_open_module_summary(1);
  const auto began=std::chrono::steady_clock::now();
  for(unsigned i=0;i<1000;++i)assert(!detail_exchange.tryPull());
  assert(std::chrono::steady_clock::now()-began<std::chrono::milliseconds(500));
  assert(records[1].addr==0x20&&!records[1].valid&&records[1].caps==456);
  release=true;old.get();assert(!detail_exchange.tryPull());
  {OfeDisplayDetailExchange<DisplayModuleDetail>::TransportGuard guard(detail_exchange,true);
    assert(!records[0].valid&&records[0].addr==0x20);
    assert(!detail_exchange.accepts(0x10)&&detail_exchange.accepts(0x20));fill(0x20,33);}
  assert(detail_exchange.tryPull()&&records[1].values[8191]==33);
  detail_exchange.requestIfChanged(0x20);
  {OfeDisplayDetailExchange<DisplayModuleDetail>::TransportGuard guard(detail_exchange,false);assert(records[0].valid);}
  detail_exchange.requestIfChanged(0);
  {OfeDisplayDetailExchange<DisplayModuleDetail>::TransportGuard guard(detail_exchange,true);
    assert(detail_exchange.accepts(0x10)&&detail_exchange.accepts(0x20));fill(0x10,44);}
  assert(!detail_exchange.tryPull()&&records[1].addr==0x20); // Background Home fetch, not a GUI selection.
  lv_open_module_summary(0);
  std::atomic<bool> finished{false};
  auto writer=std::async(std::launch::async,[&]{
    for(unsigned i=0;i<5000;++i) {
      OfeDisplayDetailExchange<DisplayModuleDetail>::TransportGuard guard(detail_exchange,true);
      fill(0x10,uint8_t(i));
    }
    finished=true;
  });
  while(!finished.load())if(detail_exchange.tryPull()) {
    assert(records[1].valid&&records[1].addr==0x10);
    for(auto value:records[1].values)assert(value==records[1].values[0]);
  }
  writer.get();detail_exchange.tryPull();assert(records[1].values[0]==uint8_t(4999));
  std::cout<<"PASS: actual navigation, cache/mutex OOM, nonblocking GUI, old-selection rejection, background fetch, same-task fallback and consistent concurrent 8KB snapshots\n";
}
