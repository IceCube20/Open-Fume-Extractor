#pragma once
#include "NodeCliHelp.h"
#include <esp_heap_caps.h>
static ofe_node_cli::Session fan_cli_session;
static_assert(ofe_node_cli::Header + ofe_node_cli::TextPerPage == jbc_rs485::MAX_PAYLOAD, "CLI page must fit OFE payload");
static jbc_rs485::BusStats fan_cli_bus_stats;
static uint32_t fan_cli_reboot_due = 0;

// Caller owns the existing module StateGuard. Formatting has fixed capacity;
// neither Serial output nor a second bus owner is introduced under this guard.
static void fan_cli_execute(const char* command, char* output, size_t capacity) {
  if (node_diagnostics.command(command, output, capacity)) return;
  ofe_node_cli::Text text(output, capacity);
  if (!strcmp(command, "help") || !strcmp(command, "?")) {
    ofe_node_cli_help::basic(text,"Fan/IO");
    ofe_node_cli_help::entry(text,"io","Show IO and fan state");
  } else if (!strcmp(command, "info")) {
    text.add("Fan/IO FW %s\nuid=%016llX addr=0x%02X cli=1\nuptime=%lu s\n", OFE_MODULE_FW_VERSION,
      (unsigned long long)module_uid(), unsigned(module_addr), (unsigned long)(millis()/1000UL));
  } else if (!strcmp(command, "status")) {
    text.add("MCU=%s eco=%u update=%u\noutput=%u power=%u/1000 RPM=%u fault=0x%04X\nCPU=%u%% loop-max=%u ms\n",
      last_master_ms && uint32_t(millis()-last_master_ms)<=OFE_STATUS_LED_MASTER_TIMEOUT_MS ? "online" : "offline",
      unsigned(module_eco_mode), unsigned(fw_update_active), unsigned(output_enabled), unsigned(output_power),
      unsigned(fan_rpm), unsigned(fault_mask), unsigned(cpu_load_pct), unsigned(loop_max_ms));
  } else if (!strcmp(command, "heap")) {
    text.add("heap-free=%u minimum=%u largest-internal=%u PSRAM-free=%u bytes\n",
      unsigned(ESP.getFreeHeap()), unsigned(ESP.getMinFreeHeap()),
      unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)), unsigned(ESP.getFreePsram()));
  } else if (!strcmp(command, "tasks")) {
    text.add("executor=%s core=%u stack-reserve=%u bytes\nRS485-worker=%s\n", pcTaskGetName(nullptr),
      unsigned(xPortGetCoreID()), unsigned(uxTaskGetStackHighWaterMark(nullptr)), rs485_worker.active() ? "active" : "loop fallback");
  } else if (!strcmp(command, "busdiag") || !strcmp(command, "bus")) {
    text.add("OFE RS485 %u baud\nRX=%lu TX=%lu CRC=%lu length=%lu version=%lu escape=%lu overflow=%lu short=%lu\n",
      unsigned(RS485_BAUD), (unsigned long)fan_cli_bus_stats.rx_frames, (unsigned long)fan_cli_bus_stats.tx_frames,
      (unsigned long)fan_cli_bus_stats.crc_errors, (unsigned long)fan_cli_bus_stats.bad_length,
      (unsigned long)fan_cli_bus_stats.bad_version, (unsigned long)fan_cli_bus_stats.escape_errors,
      (unsigned long)fan_cli_bus_stats.overflow_errors, (unsigned long)fan_cli_bus_stats.short_frames);
  } else if (!strcmp(command, "faults")) {
    text.add("MCU link: %s\n", last_master_ms && uint32_t(millis()-last_master_ms)<=OFE_STATUS_LED_MASTER_TIMEOUT_MS ? "online" : "offline");
    ofe_node_faults::output(text, 2, fault_mask);
  } else if (!strcmp(command, "io")) {
    text.add("inputs=0x%04X raw=0x%04X outputs=0x%04X\nPWM-pin=%u tacho-pin=%u PWM=%u Hz minimum=%u RPM\n",
      unsigned(io_input_mask), unsigned(io_input_raw_mask), unsigned(io_output_mask),
      unsigned(hw_config.fan_pwm_pin), unsigned(hw_config.fan_tacho_pin), unsigned(fan_pwm_frequency_hz), unsigned(hw_config.fan_min_rpm));
  } else if (!strcmp(command,"reboot") || !strcmp(command,"restart")) {
    text.add("Use reboot confirm. Restart is blocked during updates or active outputs.\n");
  } else if (!strcmp(command, "reboot confirm")) {
    if (fw_update_active || output_enabled || io_output_mask) text.add("BUSY: update or outputs active; reboot refused\n");
    else { fan_cli_reboot_due = millis() + 300U; if (!fan_cli_reboot_due) fan_cli_reboot_due = 1; text.add("Restart scheduled\n"); }
  } else text.add("Unknown command. Type help.\n");
}

static void fan_cli_handle(const Frame& request) {
  if (request.src != ADDR_MASTER || request.dst != module_addr) return;
  Frame response;
  response.dst = request.src; response.src = module_addr; response.seq = request.seq;
  response.cmd = uint8_t(ofe_node_cli::Command | 0x80);
  response.len = fan_cli_session.handle(request.payload, request.len, millis(), fw_update_active,
    fan_cli_execute, response.payload);
  bus.send(response);
}

static void fan_cli_tick() {
  static char line[ofe_node_cli::MaxCommand + 1] = {}, reply[ofe_node_cli::MaxOutput] = {};
  static size_t length = 0, sent = 0, total = 0;
  static bool overflow = false;
  static uint32_t last_char = 0;
  if (sent < total) {
    size_t count = size_t(Serial.availableForWrite());
    if (count > 64) count = 64;
    if (count > total - sent) count = total - sent;
    if (count) sent += Serial.write(reinterpret_cast<const uint8_t*>(reply + sent), count);
  } else {
    bool ready = false;
    for (unsigned n = 0; n < 64 && Serial.available(); ++n) {
      const int c = Serial.read();
      if (c == '\r' || c == '\n') { ready = length || overflow; if (ready) break; }
      else if ((c == '\b' || c == 127) && length && !overflow) --length;
      else if (c >= 32 && c <= 126) {
        if (length < sizeof(line)-1 && !overflow) line[length++] = char(c); else overflow = true;
      } else overflow = true;
      last_char = millis();
    }
    if ((length || overflow) && uint32_t(millis()-last_char)>=1200U) ready = true;
    if (ready) {
      line[length] = 0;
      char normalized[ofe_node_cli::MaxCommand+1] = {};
      if (overflow || !ofe_node_cli::normalize(line, normalized)) snprintf(reply,sizeof(reply),"Invalid/too long command\n");
      else {
        OfeRs485Task::StateGuard guard(rs485_worker);
        if (fw_update_active) snprintf(reply,sizeof(reply),"BUSY: firmware update active\n");
        else fan_cli_execute(normalized, reply, sizeof(reply)-16);
      }
      size_t used = strlen(reply);
      snprintf(reply+used, sizeof(reply)-used, "fanio> ");
      total = strlen(reply); sent = length = 0; overflow = false;
    }
  }
  bool restart = false;
  {
    OfeRs485Task::StateGuard guard(rs485_worker);
    if (fan_cli_reboot_due && int32_t(millis()-fan_cli_reboot_due)>=0) {
      restart = !fw_update_active && !output_enabled && !io_output_mask;
      fan_cli_reboot_due = 0;
    }
  }
  if (restart) {
    OfeRs485Task::StateGuard guard(rs485_worker);
    if (!fw_update_active && !output_enabled && !io_output_mask) ESP.restart();
  }
}
