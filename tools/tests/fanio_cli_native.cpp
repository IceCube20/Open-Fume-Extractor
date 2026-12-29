#include "NodeCliProtocol.h"
#include "NodeCliHelp.h"
#include "node_cli_diagnostics_stub.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <initializer_list>
#define OFE_MODULE_FW_VERSION "1.1.88RC"
#define OFE_STATUS_LED_MASTER_TIMEOUT_MS 8000U
#define RS485_BAUD 250000
constexpr unsigned MALLOC_CAP_INTERNAL=1,MALLOC_CAP_8BIT=2;
static uint32_t now=10000,fan_cli_reboot_due=0,last_master_ms=9000;
static unsigned module_addr=32,output_power=300,fan_rpm=1200,fault_mask=0,cpu_load_pct=12,loop_max_ms=2,io_input_mask=1,io_input_raw_mask=1,io_output_mask=0,fan_pwm_frequency_hz=1000;
static bool module_eco_mode=false,fw_update_active=false,output_enabled=false;
static struct {unsigned fan_pwm_pin=19,fan_tacho_pin=21,fan_min_rpm=500;} hw_config;
static struct {unsigned rx_frames=10,tx_frames=9,crc_errors=1,bad_length=0,bad_version=0,escape_errors=0,overflow_errors=0,short_frames=0;} fan_cli_bus_stats;
static struct {bool active(){return true;}} rs485_worker;
static struct {unsigned getFreeHeap(){return 200000;}unsigned getMinFreeHeap(){return 190000;}unsigned getFreePsram(){return 0;}} ESP;
static uint32_t millis(){return now;}
static uint64_t module_uid(){return 0x12345678;}
static unsigned heap_caps_get_largest_free_block(unsigned){return 180000;}
static const char* pcTaskGetName(void*){return "testTask";}
static unsigned xPortGetCoreID(){return 1;}
static unsigned uxTaskGetStackHighWaterMark(void*){return 4096;}
#include "fanio_cli_execute.inc.h"
int main(){
 char out[1024];
 for(const char* command:{"help","info","status","heap","tasks","busdiag","bus","io","resetinfo","crash","faults"}){
  memset(out,'X',sizeof(out));fan_cli_execute(command,out,sizeof(out));assert(strlen(out)>0&&strlen(out)<sizeof(out));assert(fan_cli_reboot_due==0);
  if(strcmp(command,"help"))assert(strlen(out)<182);
 }
 output_enabled=true;fan_cli_execute("reboot confirm",out,sizeof(out));assert(strstr(out,"refused")&&fan_cli_reboot_due==0);
 output_enabled=false;io_output_mask=2;fan_cli_execute("reboot confirm",out,sizeof(out));assert(strstr(out,"refused")&&fan_cli_reboot_due==0);
 io_output_mask=0;fw_update_active=true;fan_cli_execute("reboot confirm",out,sizeof(out));assert(strstr(out,"refused")&&fan_cli_reboot_due==0);
 fw_update_active=false;fan_cli_execute("reboot",out,sizeof(out));assert(strstr(out,"reboot confirm")&&fan_cli_reboot_due==0);
 fan_cli_execute("reboot confirm",out,sizeof(out));assert(strstr(out,"scheduled")&&fan_cli_reboot_due==10300);
 fan_cli_reboot_due=0;fan_cli_execute("set power 100",out,sizeof(out));assert(strstr(out,"Unknown")&&!output_enabled&&output_power==300);
 puts("PASS: actual Fan/IO CLI commands and guarded/deferred reboot, no output mutation");
}
