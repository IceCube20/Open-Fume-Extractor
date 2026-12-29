#include "NodeCliHelp.h"
#include "NodeCliSupport.h"
#include "node_cli_diagnostics_stub.h"
#include <atomic>
#include <assert.h>
#include <initializer_list>
#include <string>
#define __attribute__(x)
static void debug_print(const char*) {}
#define OFE_MODULE_FW_VERSION "test"
#define OFE_STATUS_LED_MASTER_TIMEOUT_MS 8000U
#define RS485_BAUD 250000
enum {MODULE_FAN_IO_PRO=3,MODULE_JBC_BUS=1,MODULE_JBC_USB=9,MODULE_WELLER_ZERO_SMOG=5,MODULE_UNIVERSAL_RS232=7,MODULE_MODBUS_RTU=8};
enum {FAST_FLAG_CONNECTED=1,FAST_FLAG_ERROR_PENDING=4};
constexpr unsigned MALLOC_CAP_INTERNAL=1,MALLOC_CAP_8BIT=2;
static uint32_t now=10000,module_addr=32,node_cli_reboot_due=0;
static unsigned cpu_load_pct=12,loop_max_ms=2,work_mask=0,stand_mask=0,fast_flags=0,stat_error=0;
static unsigned output_power=300,fan_rpm=1200,fault_mask=0,io_input_mask=1,io_output_mask=0,profile_entity_count=3;
static bool module_eco_mode=false,output_enabled=false,profile_active=false,local_online=false;
static std::atomic<bool> fw_update_active{false};
static std::atomic<uint32_t> last_master_ms{9000},fw_update_reboot_ms{0},node_cli_telemetry{(12U<<16)|2U},display_node_cli_reboot_due{0};
static struct {bool update_active=false;} status;
static struct {unsigned getFreeHeap(){return 200000;}unsigned getMinFreeHeap(){return 190000;}unsigned getFreePsram(){return 1000000;}} ESP;
static struct {bool busy=false;bool active(){return true;}bool ioBusy(){return busy;}} rs485_worker;
static struct {bool isRunning(){return false;}} Update;
namespace jbc_rs485 {struct BusStats {unsigned rx_frames=10,tx_frames=9,crc_errors=1,bad_length=0,bad_version=0,escape_errors=0,overflow_errors=0,short_frames=0;};}
static jbc_rs485::BusStats node_cli_stats,display_node_cli_stats;
static struct {jbc_rs485::BusStats stats(){return {};}} bus;
static int display_node_cli_stats_mux=0;
#define portENTER_CRITICAL(x) ((void)(x))
#define portEXIT_CRITICAL(x) ((void)(x))
static uint32_t millis(){return now;}
static uint64_t module_uid(){return 0x12345678;}
static unsigned heap_caps_get_largest_free_block(unsigned){return 180000;}
static const char* pcTaskGetName(void*){return "testTask";}
static unsigned xPortGetCoreID(){return 1;}
static unsigned uxTaskGetStackHighWaterMark(void*){return 4096;}
static bool profile_output_enabled_active(){return profile_active;}
static bool local_device_online_now(uint32_t){return local_online;}
static const char* ofe_module_default_name(unsigned){return "Test node";}
#ifdef OFE_TEST_DISPLAY
#define OFE_NODE_CLI_NAME "Display P4 800x480"
static bool display_node_cli_defer_restart(){return false;}
#include "display_cli_execute.inc.h"
#define EXECUTE display_node_cli_execute
#define REBOOT_DUE display_node_cli_reboot_due
#else
#include "node_cli_adapter_test.inc.h"
#include "node_cli_execute.inc.h"
#define EXECUTE node_cli_execute
#define REBOOT_DUE node_cli_reboot_due
#endif
int main(){
 char output[1024];uint8_t wire[192],request[11]={ofe_node_cli::Version};
 for(const char* command:{"help","info","status","heap","tasks","busdiag","bus"}){
   EXECUTE(command,output,sizeof(output));assert(output[0]&&strlen(output)<sizeof(output)-1);
   assert(!strstr(output,"Unknown"));assert(!REBOOT_DUE);
 }
 EXECUTE("help",output,sizeof(output));
#ifndef OFE_TEST_DISPLAY
 for(const char* command:{"resetinfo","crash","faults"}){
   EXECUTE(command,output,sizeof(output));assert(output[0]&&!strstr(output,"Unknown command"));
 }
 EXECUTE("help",output,sizeof(output));
#endif
 assert(strstr(output,ofe_node_cli_help::Header)==output&&strstr(output,"Target: "));
 assert(strstr(output,"reboot confirm")&&strstr(output,"updates/outputs are idle\n"));
 ofe_node_cli::Session session;ofe_node_cli::put32(request+1,123);memcpy(request+7,"help",4);
 std::string joined;uint16_t offset=0;ofe_node_cli::Page page;
 do{
   ofe_node_cli::put16(request+5,offset);
   const auto n=session.handle(request,offset?7:11,now,false,EXECUTE,wire);
   assert(ofe_node_cli::decode(wire,n,123,offset,page));
   joined.append(page.text,page.count);offset+=page.count;
 }while(offset<page.total);
 assert(joined==output); // Full multi-page help, not just its first packet.
 EXECUTE("reboot",output,sizeof(output));assert(strstr(output,"reboot confirm")&&!REBOOT_DUE);
 fw_update_active=true;EXECUTE("reboot confirm",output,sizeof(output));assert(strstr(output,"refused")&&!REBOOT_DUE);
 fw_update_active=false;
#ifndef OFE_TEST_DISPLAY
 work_mask=1;output_enabled=true;profile_active=true;
 EXECUTE("reboot confirm",output,sizeof(output));assert(strstr(output,"refused")&&!REBOOT_DUE);
 work_mask=0;output_enabled=false;profile_active=false;
 EXECUTE("local",output,sizeof(output));assert(output[0]&&!strstr(output,"Unknown"));
#endif
 EXECUTE("reboot confirm",output,sizeof(output));assert(strstr(output,"scheduled")&&REBOOT_DUE==10300);
 EXECUTE("set power 100",output,sizeof(output));assert(strstr(output,"Unknown")&&!output_enabled);
 struct Gate{uint8_t type,major,minor,patch;uint32_t caps;};
 for(const Gate g: {Gate{1,1,1,78,0},{2,1,1,88,0},{3,1,1,84,0},{5,1,1,92,0},{6,1,0,53,1UL<<28},{6,1,0,72,1UL<<27},{6,1,4,92,1UL<<23},{6,1,4,62,0},{7,1,0,88,0},{8,1,0,75,0},{9,1,1,94,0}}){
   assert(ofe_node_cli::supported(g.type,g.major,g.minor,g.patch,g.caps));
   assert(!ofe_node_cli::supported(g.type,g.major,g.minor,g.patch-1,g.caps));
 }
 assert(!ofe_node_cli::supported(4,255,255,255,0));
 assert(ofe_node_cli::outputCapacity(6)==ofe_node_cli::MaxMcuOutput);
 assert(ofe_node_cli::outputCapacity(2)==ofe_node_cli::MaxOutput);
 for(const Gate g:{Gate{1,1,1,79,0},{2,1,1,90,0},{3,1,1,85,0},{5,1,1,93,0},
     {6,1,0,55,1UL<<28},{6,1,0,74,1UL<<27},{6,1,4,94,1UL<<23},{6,1,4,64,0},
     {7,1,0,89,0},{8,1,0,76,0},{9,1,1,95,0}}){
   assert(ofe_node_cli::diagnosticsSupported(g.type,g.major,g.minor,g.patch,g.caps));
   assert(!ofe_node_cli::diagnosticsSupported(g.type,g.major,g.minor,g.patch-1,g.caps));
 }
 puts("PASS: actual node executor, full paged help, read-only commands, guarded reboot and all firmware gates");
}
