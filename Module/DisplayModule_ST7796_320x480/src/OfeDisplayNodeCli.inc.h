#pragma once
#include "NodeCliHelp.h"
#include "OfeDisplayCliRemote.h"
static ofe_display_cli::RemoteSession* display_node_cli_session = nullptr;
static std::atomic<bool> display_node_cli_restart_after_reply{false};
static void serial_cli_execute(char* command);
static void display_node_cli_begin() {
  void* memory = heap_caps_malloc(sizeof(ofe_display_cli::RemoteSession), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (memory) display_node_cli_session = new (memory) ofe_display_cli::RemoteSession();
  else debug_println("CLI: PSRAM reply allocation failed; remote CLI unavailable");
}
static bool display_node_cli_defer_restart() {
  if (!display_cli_capture.active()) return false;
  display_node_cli_restart_after_reply.store(true, std::memory_order_release);
  return true;
}
static std::atomic<uint32_t> display_node_cli_reboot_due{0};
static portMUX_TYPE display_node_cli_stats_mux=portMUX_INITIALIZER_UNLOCKED;
static jbc_rs485::BusStats display_node_cli_stats;

// Only the bus owner reads Link::stats(); the CLI receives this small copy.
static void display_node_cli_publish_stats() {
  static uint32_t last=0;
  const uint32_t now=millis();if(uint32_t(now-last)<100U)return;last=now;
  const auto copy=bus.stats();
  portENTER_CRITICAL(&display_node_cli_stats_mux);display_node_cli_stats=copy;portEXIT_CRITICAL(&display_node_cli_stats_mux);
}
static bool display_node_cli_busy() {
  return fw_update_active.load() || fw_update_reboot_ms.load() || display_node_cli_reboot_due.load() || status.update_active;
}
static bool __attribute__((noinline)) display_node_cli_diagnostics(const char* command) {
  if (!ofe_node_diag::handles(command)) return false;
  char reply[ofe_node_cli::MaxOutput];
  node_diagnostics.command(command, reply, sizeof(reply));
  debug_print(reply);
  return true;
}
// Caller owns StatusExchange::TransportGuard. No GUI lock or LVGL calls here.
static void display_node_cli_execute(const char* command,char* output,size_t capacity) {
  ofe_node_cli::Text text(output,capacity);
  if(!strcmp(command,"help")||!strcmp(command,"?"))ofe_node_cli_help::basic(text,OFE_NODE_CLI_NAME);
  else if(!strcmp(command,"info"))text.add("%s FW %s\nuid=%016llX addr=0x%02X cli=1\nuptime=%lu s\n",OFE_NODE_CLI_NAME,OFE_MODULE_FW_VERSION,(unsigned long long)module_uid(),unsigned(module_addr),(unsigned long)(millis()/1000U));
  else if(!strcmp(command,"status")){
    const uint32_t telemetry=node_cli_telemetry.load(std::memory_order_relaxed);
    const uint32_t master=last_master_ms.load();
    text.add("MCU=%s eco=%u update=%u\nCPU=%u%% loop-max=%u ms\n",master&&uint32_t(millis()-master)<=OFE_STATUS_LED_MASTER_TIMEOUT_MS?"online":"offline",unsigned(module_eco_mode),unsigned(fw_update_active.load()),unsigned(telemetry>>16),unsigned(telemetry&65535U));
  }else if(!strcmp(command,"heap"))text.add("heap-free=%u minimum=%u largest-internal=%u PSRAM-free=%u bytes\n",unsigned(ESP.getFreeHeap()),unsigned(ESP.getMinFreeHeap()),unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)),unsigned(ESP.getFreePsram()));
  else if(!strcmp(command,"tasks"))text.add("executor=%s core=%u stack-reserve=%u bytes\n",pcTaskGetName(nullptr),unsigned(xPortGetCoreID()),unsigned(uxTaskGetStackHighWaterMark(nullptr)));
  else if(!strcmp(command,"busdiag")||!strcmp(command,"bus")){
    jbc_rs485::BusStats stats;
    portENTER_CRITICAL(&display_node_cli_stats_mux);stats=display_node_cli_stats;portEXIT_CRITICAL(&display_node_cli_stats_mux);
    text.add("Physical RS485 counters (CLI also available via WLAN)\nRX=%lu TX=%lu CRC=%lu length=%lu version=%lu escape=%lu overflow=%lu short=%lu\n",(unsigned long)stats.rx_frames,(unsigned long)stats.tx_frames,(unsigned long)stats.crc_errors,(unsigned long)stats.bad_length,(unsigned long)stats.bad_version,(unsigned long)stats.escape_errors,(unsigned long)stats.overflow_errors,(unsigned long)stats.short_frames);
  }else if(!strcmp(command,"reboot")||!strcmp(command,"restart"))text.add("Use reboot confirm. Restart is blocked during updates.\n");
  else if(!strcmp(command,"reboot confirm")){
    if(display_node_cli_busy())text.add("BUSY: update active; reboot refused\n");
    else {if (!display_node_cli_defer_restart()) {uint32_t due=millis()+300U;display_node_cli_reboot_due.store(due?due:1U);}text.add("Restart scheduled\n");}
  }else text.add("Unknown command. Type help.\n");
}
static void display_node_cli_handle(const Frame& request) {
  if(request.dst!=module_addr||request.src!=ADDR_MASTER)return;
  Frame response;response.src=module_addr;response.dst=request.src;response.seq=request.seq;response.cmd=uint8_t(ofe_node_cli::Command|0x80);
  const bool restarting = display_node_cli_restart_after_reply.load(std::memory_order_acquire);
  if (display_node_cli_session)
    response.len=display_node_cli_session->handle(request.payload,request.len,millis(),
      display_node_cli_busy() || (restarting && display_node_cli_session->deliveredOrExpired(millis())),response.payload);
  else {response.len=1;response.payload[0]=6;}
  bus.send(response);
}
static bool display_node_cli_local(const char* command) {
  if(strcmp(command,"info")&&strcmp(command,"bus")&&strcmp(command,"reboot")&&strcmp(command,"restart")&&strcmp(command,"reboot confirm")
#ifndef OFE_NODE_CLI_LOCAL_BUSDIAG
      &&strcmp(command,"busdiag")
#endif
      )return false;
  static char reply[ofe_node_cli::MaxOutput];
  if(!display_caches_ready){debug_println("CLI: display state unavailable");return true;}
  {
    DisplayStatusExchange::TransportGuard guard(status_exchange);
    if(display_node_cli_busy())snprintf(reply,sizeof(reply),"BUSY: update active\n");
    else display_node_cli_execute(command,reply,sizeof(reply));
  }
  debug_print(reply);
  return true;
}
static void display_node_cli_tick() {
  if (display_node_cli_session && display_node_cli_session->begin()) {
    char command[ofe_node_cli::MaxCommand + 1];
    memcpy(command, display_node_cli_session->command(), sizeof(command));
    bool busy;
    {
      DisplayStatusExchange::TransportGuard guard(status_exchange);
      busy = display_node_cli_busy();
    }
    display_cli_capture.begin(display_node_cli_session->output(), ofe_display_cli::Capacity);
    if (busy) debug_println("BUSY: update active; command not executed");
    else if (!rs485_task_started) debug_println("BUSY: dedicated transport task unavailable; use local serial CLI");
    else serial_cli_execute(command);
    display_cli_capture.finish();
    display_node_cli_session->finish(millis());
  }
  if (display_node_cli_restart_after_reply.load(std::memory_order_acquire) &&
      display_node_cli_session && display_node_cli_session->deliveredOrExpired(millis())) {
    display_node_cli_restart_after_reply.store(false, std::memory_order_release);
    uint32_t due = millis() + 300U;
    display_node_cli_reboot_due.store(due ? due : 1U);
  }
  const uint32_t due=display_node_cli_reboot_due.load();if(!due||int32_t(millis()-due)<0)return;
  if(!display_caches_ready)return;
  DisplayStatusExchange::TransportGuard guard(status_exchange);
  display_node_cli_reboot_due.store(0);
  if(!display_node_cli_busy())ESP.restart();
}
