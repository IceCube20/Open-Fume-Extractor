#pragma once
#include "NodeCliHelp.h"
#include <esp_heap_caps.h>
static ofe_node_cli::Session node_cli_session;
static jbc_rs485::BusStats node_cli_stats;
static uint32_t node_cli_reboot_due = 0;
static_assert(ofe_node_cli::Header + ofe_node_cli::TextPerPage <= jbc_rs485::MAX_PAYLOAD, "CLI reply exceeds OFE frame");

// NodeCliAdapter supplies type, busy/active predicates and protected details.
// Both bus and local callers own the existing StateGuard during execution.
static void node_cli_execute(const char* command, char* output, size_t capacity) {
  if (node_diagnostics.command(command, output, capacity)) return;
  ofe_node_cli::Text text(output, capacity);
  if (!strcmp(command,"help") || !strcmp(command,"?")) {
    ofe_node_cli_help::basic(text,ofe_module_default_name(OFE_NODE_CLI_TYPE));
    ofe_node_cli_help::entry(text,"local","Show local interface details");
    if (OFE_NODE_CLI_TYPE==MODULE_FAN_IO_PRO) ofe_node_cli_help::entry(text,"io","Show IO and fan state");
  } else if (!strcmp(command,"info")) {
    text.add("%s FW %s\nuid=%016llX addr=0x%02X cli=1\nuptime=%lu s\n",ofe_module_default_name(OFE_NODE_CLI_TYPE),OFE_MODULE_FW_VERSION,
      (unsigned long long)module_uid(),unsigned(module_addr),(unsigned long)(millis()/1000U));
  } else if (!strcmp(command,"status")) {
    text.add("MCU=%s eco=%u update=%u\nCPU=%u%% loop-max=%u ms\n",last_master_ms&&uint32_t(millis()-last_master_ms)<=OFE_STATUS_LED_MASTER_TIMEOUT_MS?"online":"offline",
      unsigned(module_eco_mode),unsigned(fw_update_active),unsigned(cpu_load_pct),unsigned(loop_max_ms));
    node_cli_details(text);
  } else if (!strcmp(command,"faults")) node_cli_faults(text);
  else if (!strcmp(command,"local") || (OFE_NODE_CLI_TYPE==MODULE_FAN_IO_PRO && !strcmp(command,"io"))) node_cli_details(text);
  else if (!strcmp(command,"heap")) {
    text.add("heap-free=%u minimum=%u largest-internal=%u PSRAM-free=%u bytes\n",unsigned(ESP.getFreeHeap()),unsigned(ESP.getMinFreeHeap()),
      unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)),unsigned(ESP.getFreePsram()));
  } else if (!strcmp(command,"tasks")) {
    text.add("executor=%s core=%u stack-reserve=%u bytes\nRS485-worker=%s\n",pcTaskGetName(nullptr),unsigned(xPortGetCoreID()),
      unsigned(uxTaskGetStackHighWaterMark(nullptr)),rs485_worker.active()?"active":"loop fallback");
  } else if (!strcmp(command,"busdiag") || !strcmp(command,"bus")) {
    text.add("OFE RS485 %u baud\nRX=%lu TX=%lu CRC=%lu length=%lu version=%lu escape=%lu overflow=%lu short=%lu\n",unsigned(RS485_BAUD),
      (unsigned long)node_cli_stats.rx_frames,(unsigned long)node_cli_stats.tx_frames,(unsigned long)node_cli_stats.crc_errors,
      (unsigned long)node_cli_stats.bad_length,(unsigned long)node_cli_stats.bad_version,(unsigned long)node_cli_stats.escape_errors,
      (unsigned long)node_cli_stats.overflow_errors,(unsigned long)node_cli_stats.short_frames);
  } else if (!strcmp(command,"reboot") || !strcmp(command,"restart")) text.add("Use reboot confirm. Restart is blocked during updates or active outputs.\n");
  else if (!strcmp(command,"reboot confirm")) {
    if (node_cli_busy() || node_cli_active()) text.add("BUSY: update, local IO or activity active; reboot refused\n");
    else { node_cli_reboot_due=millis()+300U;if(!node_cli_reboot_due)node_cli_reboot_due=1;text.add("Restart scheduled\n"); }
  } else text.add("Unknown command. Type help.\n");
}
static void node_cli_handle(const Frame& request) {
  if(request.src!=ADDR_MASTER || request.dst!=module_addr)return;
  Frame response;response.src=module_addr;response.dst=request.src;response.seq=request.seq;
  response.cmd=uint8_t(ofe_node_cli::Command|0x80);
  response.len=node_cli_session.handle(request.payload,request.len,millis(),node_cli_busy(),node_cli_execute,response.payload);
  bus.send(response);
}
static void node_cli_tick() {
  static char line[ofe_node_cli::MaxCommand+1]={},reply[ofe_node_cli::MaxOutput]={};
  static size_t length=0,sent=0,total=0;
  static bool overflow=false;
  static uint32_t last_char=0;
  if(sent<total){
    size_t count=size_t(Serial.availableForWrite());if(count>64)count=64;if(count>total-sent)count=total-sent;
    if(count)sent+=Serial.write(reinterpret_cast<const uint8_t*>(reply+sent),count);
  }else{
    bool ready=false;
    for(unsigned n=0;n<64 && Serial.available();++n){
      const int c=Serial.read();
      if(c=='\r'||c=='\n'){ready=length||overflow;if(ready)break;}
      else if((c=='\b'||c==127)&&length&&!overflow)--length;
      else if(c>=32&&c<=126){if(length<sizeof(line)-1&&!overflow)line[length++]=char(c);else overflow=true;}
      else overflow=true;
      last_char=millis();
    }
    if((length||overflow)&&uint32_t(millis()-last_char)>=1200U)ready=true;
    if(ready){
      line[length]=0;char normalized[ofe_node_cli::MaxCommand+1]={};
      reply[0]='\r';reply[1]='\n';char* body=reply+2;
      if(overflow||!ofe_node_cli::normalize(line,normalized))snprintf(body,sizeof(reply)-2,"Invalid/too long command\n");
      else {OfeRs485Task::StateGuard guard(rs485_worker);if(node_cli_busy())snprintf(body,sizeof(reply)-2,"BUSY: update or local IO active\n");else node_cli_execute(normalized,body,sizeof(reply)-18);}
      const size_t used=strlen(reply);snprintf(reply+used,sizeof(reply)-used,"node> ");
      total=strlen(reply);sent=length=0;overflow=false;
    }
  }
  {
    OfeRs485Task::StateGuard guard(rs485_worker);
    if(node_cli_reboot_due&&int32_t(millis()-node_cli_reboot_due)>=0){node_cli_reboot_due=0;if(!node_cli_busy()&&!node_cli_active())ESP.restart();}
  }
}
