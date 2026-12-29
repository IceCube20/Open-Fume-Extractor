#include <atomic>
#include <cassert>
#include <cstdlib>
#include <new>
#include <string>
#include "NodeCliProtocol.h"
#include "node_cli_diagnostics_stub.h"
#define __attribute__(x)
using TaskHandle_t=void*;
static TaskHandle_t xTaskGetCurrentTaskHandle(){return reinterpret_cast<void*>(1);}
#include "OfeDisplayCliCapture.h"
static OfeDisplayCliCapture display_cli_capture;
static std::string serial_output;
static void debug_print(const char* s){if(!display_cli_capture.write(s))serial_output+=s;}
static void debug_println(const char* s){if(!display_cli_capture.write(s,true)){serial_output+=s;serial_output+='\n';}}
static uint32_t now=1000;
static uint32_t millis(){return now;}
constexpr unsigned MALLOC_CAP_SPIRAM=1,MALLOC_CAP_8BIT=2,MALLOC_CAP_INTERNAL=4;
static void* heap_caps_malloc(size_t n,unsigned caps){assert(caps==(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));return std::malloc(n);}
static unsigned heap_caps_get_largest_free_block(unsigned){return 40000;}
static unsigned guard_depth=0;
static struct DisplayStatusExchange{
  struct TransportGuard{
    explicit TransportGuard(DisplayStatusExchange&){++guard_depth;}
    ~TransportGuard(){--guard_depth;}
  };
}status_exchange;
static unsigned reboots=0,executions=0;
static struct {
  unsigned getFreeHeap(){return 50000;}
  unsigned getMinFreeHeap(){return 45000;}
  unsigned getFreePsram(){return 1000000;}
  void restart(){++reboots;}
}ESP;
constexpr uint8_t ADDR_MASTER=0;
static uint8_t module_addr=0x40;
static uint64_t module_uid(){return 1234;}
#define OFE_NODE_CLI_NAME "Test display"
#define OFE_MODULE_FW_VERSION "test"
#define OFE_STATUS_LED_MASTER_TIMEOUT_MS 8000U
static bool display_caches_ready=true,module_eco_mode=false,rs485_task_started=true;
static std::atomic<bool>fw_update_active{false};
static std::atomic<uint32_t>fw_update_reboot_ms{0},last_master_ms{900},node_cli_telemetry{0};
static struct {bool update_active=false;}status;
static const char* pcTaskGetName(void*){return "loop";}
static unsigned xPortGetCoreID(){return 1;}
static unsigned uxTaskGetStackHighWaterMark(void*){return 4096;}
using portMUX_TYPE=int;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(p) ((void)(p))
#define portEXIT_CRITICAL(p) ((void)(p))
namespace jbc_rs485 {
struct BusStats{uint32_t rx_frames=0,tx_frames=0,crc_errors=0,bad_length=0,bad_version=0,escape_errors=0,overflow_errors=0,short_frames=0;};
}
struct Frame {uint8_t src=0,dst=0,seq=0,cmd=0,len=0,payload[192]={};};
static struct {
  Frame response;
  jbc_rs485::BusStats stats(){return {};}
  void send(const Frame& f){response=f;}
}bus;
#include "OfeDisplayNodeCli.inc.h"
static void serial_cli_execute(char* command){
  assert(!guard_depth);++executions;
  if(display_node_cli_local(command))return;
  if(!strcmp(command,"help"))for(unsigned i=0;i<60;++i)debug_println("Full local help: render tile perf ppa refresh qspi timerdiag");
  else if(!strcmp(command,"render 4")){debug_println("RENDER saved=4; restarting");assert(display_node_cli_defer_restart());}
  else debug_println(command);
}
static void request(uint32_t id,const char* command=nullptr,uint16_t offset=0){
  Frame frame;frame.src=ADDR_MASTER;frame.dst=module_addr;frame.cmd=ofe_node_cli::Command;
  frame.payload[0]=ofe_node_cli::Version;ofe_node_cli::put32(frame.payload+1,id);ofe_node_cli::put16(frame.payload+5,offset);
  const size_t count=command?strlen(command):0;frame.len=uint8_t(7+count);if(count)memcpy(frame.payload+7,command,count);
  DisplayStatusExchange::TransportGuard guard(status_exchange);display_node_cli_handle(frame);
}
int main(){
  display_node_cli_begin();assert(display_node_cli_session);
  request(1,"help");assert(bus.response.len==1&&bus.response.payload[0]==4&&!executions);
  display_node_cli_tick();assert(executions==1&&serial_output.empty());
  uint16_t offset=0;std::string joined;ofe_node_cli::Page page;
  do{
    request(1,offset?nullptr:"help",offset);
    assert(ofe_node_cli::decode(bus.response.payload,bus.response.len,1,offset,page,8192,false)&&page.error==ofe_node_cli::Ok);
    joined.append(page.text,page.count);offset+=page.count;
  }while(offset<page.total);
  assert(joined.size()>1024&&joined.find("timerdiag")!=std::string::npos);
  display_node_cli_tick();assert(executions==1);
  request(2,"render 4");display_node_cli_tick();
  assert(executions==2&&display_node_cli_restart_after_reply&&!reboots&&!display_node_cli_reboot_due);
  request(2,"render 4");assert(bus.response.len>ofe_node_cli::Header);
  display_node_cli_tick();assert(display_node_cli_reboot_due==1300&&!reboots);
  request(9,"help");assert(bus.response.len==1&&bus.response.payload[0]==4);
  now=1299;display_node_cli_tick();assert(!reboots);
  now=1300;display_node_cli_tick();assert(reboots==1);
  fw_update_active=true;
  request(3,"render 4");assert(bus.response.payload[0]==4&&executions==2);
  fw_update_active=false;
  request(3,"render 4");fw_update_active=true;display_node_cli_tick();
  assert(executions==2); // OTA started after enqueue: reject without any side effect.
  fw_update_active=false;request(3,"render 4");
  assert(ofe_node_cli::decode(bus.response.payload,bus.response.len,3,0,page,8192,false));
  assert(strstr(page.text,"command not executed")&&executions==2);
  request(4,"qspi");rs485_task_started=false;display_node_cli_tick();
  assert(executions==2);
  rs485_task_started=true;request(4,"qspi");
  assert(ofe_node_cli::decode(bus.response.payload,bus.response.len,4,0,page,8192,false));
  assert(strstr(page.text,"dedicated transport task unavailable")&&executions==2);
  puts("PASS: actual display bridge, loop-only parser, transport unlocked, long help, restart after reply and queued OTA rejection");
}
