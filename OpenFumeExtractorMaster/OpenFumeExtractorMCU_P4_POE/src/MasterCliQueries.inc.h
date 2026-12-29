#pragma once
#include "NodeCliHelp.h"
// One read-only query implementation for local Serial and buffered web output.


static String master_cli_yes_no(bool v) {
  return v ? F("yes") : F("no");
}


static void master_cli_print_help(Print& out, bool read_only) {
  out.printf("%s", ofe_node_cli_help::Header);
  out.printf(ofe_node_cli_help::Target, "MCU");
  out.printf(ofe_node_cli_help::Entry, "help", "Show this help");
  out.printf(ofe_node_cli_help::Entry, "info", "Firmware and identity");
  out.printf(ofe_node_cli_help::Entry, "resetinfo", "Last reset and retained boot count");
  out.printf(ofe_node_cli_help::Entry, "crash", "Stored core dump; web: crash download");
  out.printf(ofe_node_cli_help::Entry, "faults", "MCU alarm policy and raw module faults");
  out.printf(ofe_node_cli_help::Entry, "status", "Show compact MCU status");
  out.printf(ofe_node_cli_help::Entry, "modules", "List discovered modules");
  out.printf(ofe_node_cli_help::Entry, "module <addr>", "Show one module, e.g. module 0x50");
  if (!read_only) out.printf(ofe_node_cli_help::Entry, "node <addr> <command>", "Node CLI, e.g. node 0x20 status");
  out.printf(ofe_node_cli_help::Entry, "heap", "Show heap diagnostic snapshot");
  out.printf(ofe_node_cli_help::Entry, "tasks", "Executor and stack reserve");
  if (read_only) out.printf(ofe_node_cli_help::Entry, "log", "Show serial log level");
  else out.printf(ofe_node_cli_help::Entry, "log [normal|debug]", "Show/set serial log level");
  out.printf(ofe_node_cli_help::Entry, "routes", "Show main input/output routing");
  out.printf(ofe_node_cli_help::Entry, "bus", "Show RS485 summary");
  out.printf(ofe_node_cli_help::Entry, "network", "Show WiFi/Web/mDNS settings");
  out.printf(ofe_node_cli_help::Entry, "mqtt", "Show MQTT settings/status");
  if (!read_only) out.printf(ofe_node_cli_help::Entry, "scan", "Scan known module addresses");
  if (!read_only) out.printf(ofe_node_cli_help::Entry, "monitor on|off", "Toggle 10s live status output");
  if (!read_only) out.printf(ofe_node_cli_help::Entry, "webauth reset", "Reset web login to compiled defaults");
#if OFE_WEB_HTTPS_ENABLE
  out.printf(ofe_node_cli_help::Entry, "webcert", "HTTPS status and certificate SHA-256");
  if (!read_only) out.printf(ofe_node_cli_help::Entry, "webcert reset confirm", "Replace HTTPS identity on next boot (new browser trust)");
#endif
  if (!read_only) out.printf(ofe_node_cli_help::Entry, "network reset", "Clear WiFi/Web/MQTT settings and reboot");
  if (!read_only) out.printf(ofe_node_cli_help::Entry, "restart", "Reboot MCU");
  out.println();
}


static void master_cli_print_status(Print& out) {
  const JbcModuleState& js = master_read_extractor().jbcState();
  const uint16_t power_pct = (master_read_extractor().outputPower() + 5U) / 10U;
  out.println();
  out.println(F("[MCU]"));
  out.print(F("FW        : ")); out.print(MASTER_FW_VERSION); out.println(F(" by IceCube20"));
  out.print(F("IP        : ")); out.println(current_master_ip_string());
  out.print(F("WiFi      : ")); out.print(WiFi.status() == WL_CONNECTED ? F("connected") : (captive_active ? F("setup AP") : F("offline")));
  if (WiFi.status() == WL_CONNECTED) { out.print(F(" RSSI ")); out.print(WiFi.RSSI()); out.print(F(" dBm")); }
  out.println();
  out.print(F("Modules   : ")); out.print(master_read_registry().count()); out.println();
  out.print(F("Power save: "));
  if (!master_read_scheduler().powerSaveEnabled()) out.println(F("disabled"));
  else {
    out.print(master_read_scheduler().powerSaveActive() ? F("active") : F("armed"));
    out.print(F(" after "));
    out.print(master_read_scheduler().powerSaveIdleMinutes());
    out.println(F(" min"));
  }
  out.print(F("Output    : ")); out.print(master_read_extractor().outputEnabled() ? F("on") : F("off")); out.print(F("  power ")); out.print(power_pct); out.println(F("%"));
  out.print(F("Work mask : 0x")); out.println(master_read_extractor().workMask(), HEX);
  out.print(F("Afterrun  : ")); out.print((master_read_extractor().afterrunLeftMs() + 999UL) / 1000UL); out.println(F(" s"));
  const ModuleRecord* active_jbc = master_read_registry().find(master_read_scheduler().jbcAddr());
  if (active_jbc && (active_jbc->caps & CAP_JBC_USB)) {
    const JbcUsbCoreState jbc = jbc_usb_core_state(*active_jbc);
    out.print(F("JBC       : station=")); out.print(jbc.linked ? F("yes") : F("no"));
    out.print(F(" ports="));
    if (jbc.linked || jbc.port_count) out.println(jbc.port_count);
    else out.println(F("-"));
  } else {
    out.print(F("JBC       : addr=0x")); if (js.jbc_addr < 0x10) out.print('0'); out.print(js.jbc_addr, HEX); out.print(F(" station=0x")); if (js.station_addr < 0x10) out.print('0'); out.print(js.station_addr, HEX); out.print(F(" err=0x")); out.println(js.stat_error, HEX);
  }
  out.print(F("Heap      : ")); out.print(ESP.getFreeHeap() / 1024); out.print(F(" KB free, min ")); out.print(ESP.getMinFreeHeap() / 1024); out.println(F(" KB"));
  out.print(F("CPU/Loop  : ")); out.print(cpu_load_pct); out.print(F("% / ")); out.print(loop_max_ms); out.println(F(" ms"));
  for (BaseType_t core = 0; core < configNUMBER_OF_CORES; ++core) {
    out.print(F("  Core ")); out.print(core); out.print(F(": "));
    if (cpu_core_load_valid) { out.print(cpu_core_load_pct[core]); out.println('%'); }
    else out.println('-');
  }
  out.println();
}


// Count UTF-8 characters, not bytes, so aliases keep following columns aligned.
static void master_cli_column(Print& out, const String& value, size_t width) {
  const char* text=value.c_str();size_t bytes=0,columns=0;
  while(text[bytes] && columns<width){
    ++bytes;
    while(text[bytes] && (uint8_t(text[bytes])&0xC0U)==0x80U)++bytes;
    ++columns;
  }
  out.write(reinterpret_cast<const uint8_t*>(text),bytes);
  while(columns++<width)out.write(uint8_t(' '));
  out.printf("  ");
}
static void master_cli_print_modules(Print& out) {
  out.println();
  out.println(F("Addr  Online  Type                      Name                      FW                Heap      Miss/Now    Quality"));
  out.println(F("----  ------  ------------------------  ------------------------  ----------------  --------  ----------  -------"));
  for (uint8_t i=0;i<master_read_registry().count();++i) {
    const ModuleRecord& m=master_read_registry().at(i);
    out.printf("0x%02X  %-6s  ",unsigned(m.addr),m.online?"yes":"no");
    master_cli_column(out,module_type_name_for(m),24);
    master_cli_column(out,module_display_name(m),24);
    master_cli_column(out,String(m.fw_major)+"."+String(m.fw_minor)+"."+String(m.fw_patch)+String(m.fw_suffix),16);
    master_cli_column(out,m.telemetry_valid?String(m.module_heap_free/1024)+"KB":String("-"),8);
    master_cli_column(out,String(m.miss_count)+"/"+String(m.consecutive_timeouts),10);
    out.println(module_comm_quality_text(m));
  }
  out.println();
}


static void master_cli_print_module(Print& out, uint8_t addr) {
  const ModuleRecord* m = master_read_registry().find(addr);
  if (!m) {
    out.print(F("No module at 0x")); if (addr < 0x10) out.print('0'); out.println(addr, HEX);
    return;
  }
  out.println();
  out.print(F("Module 0x")); if (m->addr < 0x10) out.print('0'); out.println(m->addr, HEX);
  out.print(F("Type      : ")); out.println(module_type_name_for(*m));
  out.print(F("Name      : ")); out.println(module_display_name(*m));
  out.print(F("Online    : ")); out.println(m->online ? F("yes") : F("no"));
  out.print(F("FW        : ")); out.print(m->fw_major); out.print('.'); out.print(m->fw_minor); out.print('.'); out.print(m->fw_patch); out.println(m->fw_suffix);
  out.print(F("UID       : ")); out.println(uid_hex(m->uid));
  out.print(F("Caps      : 0x")); out.println(m->caps, HEX);
  out.print(F("Roles     : jbc=")); out.print(master_cli_yes_no(m->role_jbc)); out.print(F(" output=")); out.println(master_cli_yes_no(m->role_output));
  out.print(F("Heap      : ")); if (m->telemetry_valid) { out.print(m->module_heap_free / 1024); out.println(F(" KB")); } else out.println(F("-"));
  out.print(F("CPU/Loop  : ")); if (m->telemetry_valid) { out.print(m->module_cpu_load_pct); out.print(F("% / ")); out.print(m->module_loop_max_ms); out.println(F(" ms")); } else out.println(F("-"));
  out.print(F("Uptime    : ")); if (m->telemetry_valid) out.println(duration_text_seconds(m->module_uptime_s)); else out.println(F("-"));
  out.print(F("Miss      : ")); out.print(m->miss_count); out.print('/'); out.println(m->consecutive_timeouts);
  out.print(F("Timeouts  : ")); out.println(m->timeout_count);
  out.print(F("Quality   : ")); out.println(module_comm_quality_text(*m));
  if (m->output_status_valid || m->role_output) {
    out.print(F("Output    : ")); out.print(m->output_enabled ? F("on") : F("off")); out.print(F(" power=")); out.print((m->output_power + 5U) / 10U); out.print(F("% rpm=")); out.print(m->output_rpm); out.print(F(" fault=0x")); out.println(m->output_fault_mask, HEX);
  }
  if (m->universal_descriptor_valid) {
    out.print(F("Descriptor: crc=0x")); out.print(m->universal_descriptor_crc, HEX); out.print(F(" entities=")); out.println(m->universal_entity_count);
  }
  if (m->caps & CAP_JBC_USB) {
    const JbcUsbCoreState jbc = jbc_usb_core_state(*m);
    out.print(F("Station   : ")); out.println(jbc.linked ? F("yes") : F("no"));
    out.print(F("Ports     : "));
    if (jbc.linked || jbc.port_count) out.println(jbc.port_count);
    else out.println(F("-"));
  }
  out.println();
}


static void master_cli_print_heap(Print& out) {
  heap_diag_sample("cli_heap");
  heap_diag_refresh_snapshot();
  const HeapDiagSnapshot& h = heap_diag_current_snapshot;
  out.println();
  out.println(F("[Heap diagnostics]"));
  out.print(F("Developer : ")); out.println(h.active ? F("on") : F("off"));
  out.print(F("Now       : free=")); out.print(h.free_now / 1024UL); out.print(F(" KB internal=")); out.print(h.internal_now / 1024UL); out.print(F(" KB largest=")); out.print(h.largest_now / 1024UL); out.print(F(" KB psram=")); out.print(h.psram_now / 1024UL); out.println(F(" KB"));
  if (h.active) {
    out.print(F("Free low  : ")); out.print(h.low_free / 1024UL); out.print(F(" KB @ ")); out.print(h.low_label); out.print(F(" [")); out.print(h.low_task); out.print(F("] ")); out.println(h.low_context);
    out.print(F("Block low : ")); out.print(h.block_largest / 1024UL); out.print(F(" KB @ ")); out.print(h.block_label); out.print(F(" [")); out.print(h.block_task); out.print(F("] ")); out.println(h.block_context);
  }
  out.println();
}


static void master_cli_print_log_mode(Print& out) {
  out.print(F("Log mode  : "));
  out.println(master_read_scheduler().serialDebugLog() ? F("debug") : F("normal"));
}


static void master_cli_print_routes(Print& out) {
  out.println();
  out.println(F("[Routing]"));
  out.print(F("Main input  : type=")); out.print(master_read_scheduler().mainInputSourceType()); out.print(F(" addr=0x")); if (master_read_scheduler().mainInputSourceAddr() < 0x10) out.print('0'); out.print(master_read_scheduler().mainInputSourceAddr(), HEX); out.print(F(" bit=")); out.println(master_read_scheduler().mainInputSourceBit());
  out.print(F("Main output : active=0x")); if (master_read_scheduler().outputAddr() < 0x10) out.print('0'); out.print(master_read_scheduler().outputAddr(), HEX); out.print(F(" preferred=0x")); if (master_read_scheduler().preferredOutputAddr() < 0x10) out.print('0'); out.println(master_read_scheduler().preferredOutputAddr(), HEX);
  const JbcModuleState& js = master_read_scheduler().controlSettings();
  out.print(F("Suction     : level=")); out.print(js.suction_level); out.print(F(" select=")); out.print(js.select_flow / 10); out.print(F("% delay_work=")); out.print(js.delay_work_sec); out.print(F("s delay_stand=")); out.print(js.delay_stand_sec); out.print(F("s continuous=")); out.println(js.continuous ? F("yes") : F("no"));
  out.println();
}


static void master_cli_print_bus(Print& out) {
  out.println();
  out.println(F("[RS485]"));
  out.print(F("Baud      : ")); out.println(RS485_BAUD);
  out.print(F("Modules   : ")); out.println(master_read_registry().count());
  uint32_t miss = 0, timeouts = 0, crc = 0;
  for (uint8_t i = 0; i < master_read_registry().count(); ++i) {
    const ModuleRecord& m = master_read_registry().at(i);
    miss += m.miss_count;
    timeouts += m.timeout_count;
    crc += m.crc_error_count;
  }
  out.print(F("Miss total: ")); out.println(miss);
  out.print(F("Timeouts  : ")); out.println(timeouts);
  out.print(F("CRC errors: ")); out.println(crc);
  out.println();
}


static void master_cli_print_mqtt(Print& out) {
  out.println();
  out.println(F("[MQTT]"));
  out.print(F("Enabled   : ")); out.println(mqtt_enabled ? F("yes") : F("no"));
  out.print(F("State     : ")); out.println(mqtt_last_state);
  String ca_snapshot;
  const bool ca_ready = mqtt_copy_ca(ca_snapshot) && ofe_mqtt_tls::validPem(ca_snapshot);
  out.print(F("TLS       : ")); out.println(mqtt_tls_enabled ? (ca_ready ? F("CA verification required") : F("blocked: CA required")) : F("off"));
  out.print(F("Host      : ")); out.print(strlen(mqtt_host) ? mqtt_host : "-"); out.print(':'); out.println(mqtt_port);
  out.print(F("Base topic: ")); out.println(strlen(mqtt_base_topic) ? mqtt_base_topic : "-");
  out.print(F("Discovery : ")); out.println(mqtt_ha_discovery ? F("on") : F("off"));
  out.println();
}


static void master_cli_print_network(Print& out) {
  out.println();
  out.println(F("[Network]"));
  out.print(F("Hostname  : ")); out.println(master_hostname);
  out.print(F("Mode      : ")); out.println(wifi_static_enabled ? F("static") : F("DHCP"));
  out.print(F("SSID      : ")); out.println(strlen(wifi_ssid) ? wifi_ssid : "-");
  out.print(F("Web user  : ")); out.println(strlen(web_auth_user) ? web_auth_user : "-");
  out.print(F("WiFi      : ")); out.println(WiFi.status() == WL_CONNECTED ? F("connected") : (captive_active ? F("setup AP") : F("offline")));
  out.print(F("IP        : ")); out.println(master_network_ip());
  out.print(F("Transport : ")); out.println(master_network_transport());
  out.print(F("mDNS      : " OFE_WEB_ORIGIN_PREFIX)); out.print(master_hostname); out.println(F(".local/"));
  if (wifi_static_enabled) {
    out.print(F("Gateway   : ")); out.println(wifi_static_gateway);
    out.print(F("Subnet    : ")); out.println(wifi_static_subnet);
    out.print(F("DNS1      : ")); out.println(wifi_static_dns1);
    out.print(F("DNS2      : ")); out.println(wifi_static_dns2);
  }
  out.println();
}



static void master_cli_print_diagnostics(Print& out,const char* command) {
  char reply[ofe_node_cli::MaxOutput];
  if (!strncmp(command,"crash read ",11) && scheduler.firmwareUpdateActive()) {
    out.println(F("BUSY: update active; crash read refused"));return;
  }
  if(node_diagnostics.command(command,reply,sizeof(reply)))out.print(reply);
}
static void master_cli_print_faults(Print& out) {
  out.println(F("MCU policy snapshot; module raw bits are shown separately"));
  if(!master_read_scheduler().mainInputSourceAvailable())out.println(F("Warning: main input unavailable/not selected"));
  if(!master_read_scheduler().outputAddr())out.println(F("Warning: main output not selected"));
  for(uint8_t i=0;i<master_read_registry().count();++i) {
    const auto& module=master_read_registry().at(i);
    const auto alarm=master_read_scheduler().moduleAlarmState(module);
    const uint16_t raw=module.output_fault_mask|module.io_fault_mask;
    if(!module.online || raw || alarm.warning() || alarm.error() || (module.jbc_link_flags&FAST_FLAG_ERROR_PENDING)) {
      out.printf("0x%02X type=%u OFE=%s policy=%s local-warning=%u local-error=%u\n",
        unsigned(module.addr),unsigned(module.type),module.online?"online":"offline",
        alarm.error()?"error":alarm.warning()?"warning":"OK",unsigned(alarm.connection_warning),unsigned(alarm.connection_error));
      if(raw) {
        char detail[768];ofe_node_cli::Text text(detail,sizeof(detail));
        ofe_node_faults::output(text,module.type,raw);out.print(detail);
      }
      if(module.jbc_link_flags&FAST_FLAG_ERROR_PENDING)out.println(F("JBC pending-error flag set"));
      if(!module.online)out.println(F("Other module data may be stale while offline"));
    }
  }
  const uint16_t error=master_read_scheduler().systemJbcError();
  if(error) {
    char detail[768];ofe_node_cli::Text text(detail,sizeof(detail));
    text.add("MCU-provided FAE error mask:\n");ofe_node_faults::output(text,1,error);out.print(detail);
  }
  out.println(F("End of snapshot; this is not a historical event log"));
}
enum class MasterCliQuery : uint8_t { None, Help, Info, Status, Modules, Module, BadModule, Heap, Log, Routes, Bus, Mqtt, Network, Tasks, Webcert, Diagnostics, Faults };
static MasterCliQuery master_cli_query_kind(const char* command, uint8_t* address = nullptr) {
  if (!strcmp(command,"help") || !strcmp(command,"?")) return MasterCliQuery::Help;
  if (!strcmp(command,"info")) return MasterCliQuery::Info;
  if (ofe_node_diag::handles(command)) return MasterCliQuery::Diagnostics;
  if (!strcmp(command,"faults")) return MasterCliQuery::Faults;
  if (!strcmp(command,"status")) return MasterCliQuery::Status;
  if (!strcmp(command,"modules") || !strcmp(command,"mods")) return MasterCliQuery::Modules;
  if (!strcmp(command,"module") || !strcmp(command,"mod") || !strncmp(command,"module ",7) || !strncmp(command,"mod ",4)) {
    const char* arg=strchr(command,' '); uint32_t value=0;
    if (!arg) return MasterCliQuery::BadModule;
    while (*arg==' ') ++arg;
    if (!ofe_node_cli::parseUnsigned(arg,254,value,0) || !value) return MasterCliQuery::BadModule;
    if (address) *address=uint8_t(value);
    return MasterCliQuery::Module;
  }
  if (!strcmp(command,"heap") || !strcmp(command,"heap status")) return MasterCliQuery::Heap;
  if (!strcmp(command,"log")) return MasterCliQuery::Log;
  if (!strcmp(command,"routes") || !strcmp(command,"routing")) return MasterCliQuery::Routes;
  if (!strcmp(command,"bus") || !strcmp(command,"busdiag") || !strcmp(command,"rs485")) return MasterCliQuery::Bus;
  if (!strcmp(command,"mqtt")) return MasterCliQuery::Mqtt;
  if (!strcmp(command,"network") || !strcmp(command,"network status") || !strcmp(command,"wifi") || !strcmp(command,"wifi status")) return MasterCliQuery::Network;
  if (!strcmp(command,"tasks") || !strcmp(command,"stack")) return MasterCliQuery::Tasks;
  if (!strcmp(command,"webcert")) return MasterCliQuery::Webcert;
  return MasterCliQuery::None;
}
static bool master_cli_query(const char* command, Print& out, bool read_only = true) {
  uint8_t address=0;
  switch (master_cli_query_kind(command,&address)) {
    case MasterCliQuery::Help: master_cli_print_help(out,read_only); break;
    case MasterCliQuery::Diagnostics: master_cli_print_diagnostics(out,command); break;
    case MasterCliQuery::Faults: master_cli_print_faults(out); break;
    case MasterCliQuery::Info:
      out.printf("MCU FW %s\nuid=%016llX uptime=%lu s\n",MASTER_FW_VERSION,(unsigned long long)esp_uid64(),(unsigned long)(millis()/1000U)); break;
    case MasterCliQuery::Status: master_cli_print_status(out); break;
    case MasterCliQuery::Modules: master_cli_print_modules(out); break;
    case MasterCliQuery::Module: master_cli_print_module(out,address); break;
    case MasterCliQuery::BadModule: out.println(F("Usage: module 0x20")); break;
    case MasterCliQuery::Heap: master_cli_print_heap(out); break;
    case MasterCliQuery::Log: master_cli_print_log_mode(out); break;
    case MasterCliQuery::Routes: master_cli_print_routes(out); break;
    case MasterCliQuery::Bus: master_cli_print_bus(out); break;
    case MasterCliQuery::Mqtt: master_cli_print_mqtt(out); break;
    case MasterCliQuery::Network: master_cli_print_network(out); break;
    case MasterCliQuery::Tasks:
      out.printf("executor=%s core=%u stack-reserve=%u bytes\n",pcTaskGetName(nullptr),unsigned(xPortGetCoreID()),unsigned(uxTaskGetStackHighWaterMark(nullptr))); break;
    case MasterCliQuery::Webcert:
#if OFE_WEB_HTTPS_ENABLE
      out.printf("HTTPS: %s\nSHA-256: %s\n",web_tls.status(),web_tls.fingerprint());
#else
      out.println(F("HTTPS is disabled in this build"));
#endif
      break;
    default: return false;
  }
  return true;
}

