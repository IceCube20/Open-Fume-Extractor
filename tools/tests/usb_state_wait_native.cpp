#include <atomic>
#include <cassert>
#include <chrono>
#include <future>
#include <iostream>
#include <mutex>
#include <thread>
#include "OfeRs485Task.h"

static bool fail_mutex,fail_task;
static int depth;
static std::recursive_mutex mutex;
TaskHandle_t xTaskGetCurrentTaskHandle() {static thread_local int identity;return &identity;}
BaseType_t xPortGetCoreID() {return 0;}
void vTaskDelay(uint32_t) {}
BaseType_t xTaskCreatePinnedToCore(TaskFunction_t,const char*,uint32_t,void*,int,TaskHandle_t* task,int) {
  if(fail_task)return 0;*task=&mutex;return pdPASS;
}
SemaphoreHandle_t xSemaphoreCreateRecursiveMutex() {return fail_mutex?nullptr:&mutex;}
int xSemaphoreTakeRecursive(SemaphoreHandle_t,uint32_t) {mutex.lock();++depth;return pdTRUE;}
void xSemaphoreGiveRecursive(SemaphoreHandle_t) {assert(depth>0);--depth;mutex.unlock();}
void vSemaphoreDelete(SemaphoreHandle_t) {}

static OfeRs485Task rs485_worker;
enum : uint8_t {CMD_PING=1,CMD_INFO,CMD_GET_CAPS,CMD_FAST_POLL,CMD_GET_STATE,CMD_GET_TELEMETRY,
  CMD_TRACE_READ,CMD_FW_STATUS,CMD_LED_SYNC,CMD_DISCOVER_MODULES,CMD_SET_ADDRESS_UID,
  CMD_SET_LABEL,CMD_JBC_USB_CONFIG,CMD_TRACE_CONTROL,CMD_FW_BEGIN,CMD_FW_CHUNK,CMD_FW_END,
  CMD_FW_ABORT,CMD_FW_REBOOT,CMD_SET_ADDRESS,STATUS_OK=50,STATUS_BUSY,STATUS_BAD_VALUE,STATUS_UNKNOWN_CMD};
constexpr uint8_t ADDR_BROADCAST=255,ADDR_MASTER=1;
static uint8_t module_addr=0x11,response=255,handled;
static uint32_t last_master_ms;
static bool module_eco_mode,module_light_sleep_armed,aborted,restarted;
static int bus,ofe_status_leds;
struct Frame {uint8_t dst=0x11,src=1,cmd=0,len=0,payload[192]{};};
static uint32_t millis() {return 100;}
static void delay(unsigned) {}
static bool valid_module_addr(uint8_t addr) {return addr==0x12;}
struct Prefs {size_t putUChar(const char*,uint8_t){return 1;}} prefs;
struct Esp {void restart(){restarted=true;}} ESP;
static void rs485_status_response(const Frame&,uint8_t status){response=status;}
static void handle_led_sync(const Frame&){handled=CMD_LED_SYNC;}
static void rs485_discover(const Frame&){handled=CMD_DISCOVER_MODULES;}
static void rs485_set_address_uid(const Frame&){handled=CMD_SET_ADDRESS_UID;}
template<class... T> static bool ofe_handle_power_save_command(T&&...){return false;}
#define HANDLER(name,command) static void name(const Frame&){handled=command;}
HANDLER(rs485_info,CMD_INFO) HANDLER(rs485_caps,CMD_GET_CAPS)
HANDLER(rs485_fast_poll,CMD_FAST_POLL) HANDLER(rs485_get_state,CMD_GET_STATE)
HANDLER(rs485_get_telemetry,CMD_GET_TELEMETRY) HANDLER(rs485_set_label,CMD_SET_LABEL)
HANDLER(rs485_jbc_usb_config,CMD_JBC_USB_CONFIG) HANDLER(rs485_trace_control,CMD_TRACE_CONTROL)
HANDLER(rs485_trace_read,CMD_TRACE_READ) HANDLER(rs485_fw_begin,CMD_FW_BEGIN)
HANDLER(rs485_fw_chunk,CMD_FW_CHUNK) HANDLER(rs485_fw_end,CMD_FW_END)
HANDLER(rs485_fw_status,CMD_FW_STATUS)
static void fw_update_abort_local(){aborted=true;}
#include "usb_dispatch.inc.h"

int main() {
  auto noop=[](){};
  {OfeRs485Task fallback;OfeRs485Task::StateGuard guard(fallback);
    OfeRs485Task::IoPause pause(fallback);assert(!fallback.ioBusy());}
  fail_mutex=true;{OfeRs485Task failed;assert(!failed.start(noop,noop));}fail_mutex=false;
  fail_task=true;{OfeRs485Task failed;assert(!failed.start(noop,noop));}fail_task=false;
  assert(rs485_worker.start(noop,noop));
  for (unsigned repetition=0;repetition<20;++repetition) {
    std::atomic<bool> waiting{false},done{false};
    auto io=std::async(std::launch::async,[&]{
      OfeRs485Task::StateGuard first(rs485_worker),second(rs485_worker);
      assert(depth==2&&!rs485_worker.ioBusy());
      {
        OfeRs485Task::IoPause pause(rs485_worker);
        waiting=true;
        while(!done.load())std::this_thread::yield();
      }
      assert(depth==2&&!rs485_worker.ioBusy());
    });
    while(!waiting.load())std::this_thread::yield();
    auto bus_reader=std::async(std::launch::async,[&]{
      OfeRs485Task::StateGuard guard(rs485_worker);
      assert(depth==1&&rs485_worker.ioBusy());
      for(uint8_t cmd : {CMD_PING,CMD_INFO,CMD_GET_CAPS,CMD_FAST_POLL,CMD_GET_STATE,CMD_GET_TELEMETRY,CMD_TRACE_READ,CMD_FW_STATUS,CMD_FW_BEGIN,CMD_FW_CHUNK,CMD_FW_END}) {
        Frame req;req.cmd=cmd;handled=0;response=255;handle_rs485(req);
        if(cmd==CMD_PING)assert(response==STATUS_OK);else assert(handled==cmd);
      }
      for(uint8_t cmd : {CMD_SET_LABEL,CMD_JBC_USB_CONFIG,CMD_TRACE_CONTROL,CMD_SET_ADDRESS}) {
        Frame req;req.cmd=cmd;handled=0;response=255;handle_rs485(req);
        assert(response==STATUS_BUSY&&!handled&&!aborted&&!restarted);
      }
      Frame abort;abort.cmd=CMD_FW_ABORT;handle_rs485(abort);assert(aborted&&response==STATUS_OK);aborted=false;
      Frame reboot;reboot.cmd=CMD_FW_REBOOT;handle_rs485(reboot);assert(restarted&&response==STATUS_OK);restarted=false;
      Frame broadcast;broadcast.dst=ADDR_BROADCAST;
      broadcast.cmd=CMD_SET_ADDRESS_UID;handled=0;handle_rs485(broadcast);assert(!handled);
      broadcast.cmd=CMD_DISCOVER_MODULES;handle_rs485(broadcast);assert(handled==CMD_DISCOVER_MODULES);
      broadcast.cmd=CMD_LED_SYNC;handle_rs485(broadcast);assert(handled==CMD_LED_SYNC);
    });
    assert(bus_reader.wait_for(std::chrono::seconds(2))==std::future_status::ready);
    bus_reader.get();done=true;io.get();assert(!depth);
    {OfeRs485Task::StateGuard guard(rs485_worker);
      Frame req;req.cmd=CMD_FW_BEGIN;handled=0;handle_rs485(req);assert(handled==CMD_FW_BEGIN);}
  }
  std::cout<<"PASS: actual recursive IO pause, failed-task fallback, concurrent OFE reads, config gates, OTA continuity and restored ownership\n";
}
