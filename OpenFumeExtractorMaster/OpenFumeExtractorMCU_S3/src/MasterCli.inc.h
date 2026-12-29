#pragma once

// Serial CLI implementation. Included from the master sketch so it can keep
// using the sketch-local static objects while the main file stays readable.
static char serial_cli_line[96] = {0};
static uint8_t serial_cli_len = 0;
static uint32_t serial_cli_last_char_ms = 0;
static bool serial_cli_monitor_enabled = false;

static void serial_cli_prompt() {
  Serial.print(F("ofe> "));
}

static void serial_cli_set_log_mode(bool debug) {
  scheduler.setSerialDebugLog(debug);
  heap_diag_set_serial_debug(debug);
  Serial.print(F("Log mode set to "));
  Serial.println(debug ? F("debug") : F("normal"));
}

static void serial_cli_fetch(uint8_t addr, const char* normalized) {
  uint32_t id = esp_random(); if (!id) id = 1;
  uint16_t offset = 0, total = 0;
  const uint32_t started = millis();
  for (unsigned packet = 0; packet < 48U; ++packet) {
    ofe_node_cli::Page page;
    for (unsigned retry = 0; retry < 300 && uint32_t(millis() - started) < 30000U; ++retry) {
      master_cmd_node_cli(addr, id, offset, offset == 0 ? normalized : "", page);
      if (page.error != ofe_node_cli::Busy) break;
      vTaskDelay(pdMS_TO_TICKS(100));
    }
    if (page.error != ofe_node_cli::Ok || (packet && page.total != total)) {
      Serial.printf("Node CLI: %s\n", ofe_node_cli::errorName(page.error)); return;
    }
    total = page.total;
    Serial.write(reinterpret_cast<const uint8_t*>(page.text), page.count);
    offset += page.count;
    if (offset >= total) return;
    vTaskDelay(pdMS_TO_TICKS(30));
  }
  Serial.println(F("Node CLI: response limit reached"));
}

static void serial_cli_node(const char* args) {
  char address[12] = {};
  size_t used = 0;
  while (*args == ' ') ++args;
  while (*args && *args != ' ' && used + 1 < sizeof(address)) address[used++] = *args++;
  while (*args == ' ') ++args;
  uint32_t addr = 0;
  char normalized[ofe_node_cli::MaxCommand + 1] = {};
  if (!ofe_node_cli::parseUnsigned(address, 254, addr, 0) || !addr || !ofe_node_cli::normalize(args, normalized)) {
    Serial.println(F("Usage: node 0x20 status")); return;
  }
  serial_cli_fetch(uint8_t(addr), normalized);
}

static void serial_cli_execute(String command) {
  command.trim();
  String lower = command;
  lower.toLowerCase();
  if (!lower.length()) return;
#if defined(CONFIG_IDF_TARGET_ESP32P4)
  if (hosted_c6_radio_owned() && !hosted_c6().canRestart() &&
      (lower=="restart" || lower=="reboot" || lower=="network reset" || lower.startsWith("wifi ") || lower.startsWith("webauth ") || lower.startsWith("web auth ") || lower.startsWith("auth "))) {
    Serial.println(F("C6 update active; network/restart commands are temporarily blocked."));return;
  }
#endif

  if (master_cli_query_kind(lower.c_str()) == MasterCliQuery::Help) {
    master_cli_print_help(Serial, false);
    return;
  }
  if (master_cli_query_kind(lower.c_str()) != MasterCliQuery::None) {
    serial_cli_fetch(0, lower.c_str());
    return;
  }
  if (lower.startsWith("node ")) {
    serial_cli_node(command.c_str() + 5);
  } else if (lower == "log normal") {
    serial_cli_set_log_mode(false);
  } else if (lower == "log debug") {
    serial_cli_set_log_mode(true);
  } else if (lower == "scan") {
    Serial.println(F("Module scan scheduled."));
    scheduler.requestScanKnownModules(false);
  } else if (lower == "monitor on") {
    serial_cli_monitor_enabled = true;
    Serial.println(F("Monitor enabled. Status prints every 10 seconds."));
  } else if (lower == "monitor off") {
    serial_cli_monitor_enabled = false;
    Serial.println(F("Monitor disabled."));
  } else if (lower == "wifi reset" || lower == "network reset") {
    Serial.println(F("Clearing WLAN credentials, hostname, static IP, web auth and MQTT settings..."));
    netcfg_reset();
    Serial.println(F("Network settings cleared. Restarting in setup AP mode."));
    Serial.flush();
    // Network reset must not publish through a potentially stalled MQTT socket.
    delay(100);
    ESP.restart();
#if OFE_WEB_HTTPS_ENABLE
  } else if (lower == "webcert reset confirm") {
    if (master_update_active || module_update_addr || scheduler.firmwareUpdateActive() || hosted_c6_busy()) {
      Serial.println(F("Update active; certificate reset blocked.")); return;
    }
    if (!OfeWebTls::eraseIdentity()) { Serial.println(F("Certificate reset failed.")); return; }
    Serial.println(F("HTTPS identity removed; new browser trust required after reboot."));
    Serial.flush(); prepare_controlled_restart(); delay(100); ESP.restart();
#endif
  } else if (lower == "webauth reset" || lower == "web auth reset" || lower == "auth reset" || lower == "webauth clear" || lower == "web auth clear" || lower == "auth clear") {
    Serial.println(F("Clearing custom web login. Falling back to compiled defaults."));
    webauth_reset();
    Serial.print(F("Web login reset to user '"));
    Serial.print(web_auth_user);
    Serial.println(F("'. Restarting..."));
    Serial.flush();
    prepare_controlled_restart();
    delay(250);
    ESP.restart();
  } else if (lower == "restart" || lower == "reboot") {
    Serial.println(F("Restarting..."));
    Serial.flush();
    prepare_controlled_restart();
    delay(100);
    ESP.restart();
  } else {
    Serial.print(F("Unknown command: ")); Serial.println(command);
    Serial.println(F("Type 'help' for available commands."));
  }
}

static void serial_cli_tick() {
  while (Serial.available()) {
    const char c = (char)Serial.read();
    if (c == '\r' || c == '\n') {
      if (serial_cli_len) {
        Serial.println();
        serial_cli_line[serial_cli_len] = 0;
        serial_cli_execute(String(serial_cli_line));
        serial_cli_len = 0;
        serial_cli_prompt();
      }
    } else if ((c == '\b' || c == 0x7F) && serial_cli_len) {
      serial_cli_len--;
      Serial.print(F("\b \b"));
    } else if (c >= 32 && c < 127 && serial_cli_len < sizeof(serial_cli_line) - 1) {
      serial_cli_line[serial_cli_len++] = c;
      serial_cli_last_char_ms = millis();
      Serial.print(c);
    }
  }
  // Also support Arduino Serial Monitor with "No line ending" without
  // splitting normally typed commands into individual characters.
  if (serial_cli_len && (uint32_t)(millis() - serial_cli_last_char_ms) >= 1200UL) {
    Serial.println();
    serial_cli_line[serial_cli_len] = 0;
    serial_cli_execute(String(serial_cli_line));
    serial_cli_len = 0;
    serial_cli_prompt();
  }
}

static void serial_cli_task(void* parameter) {
  (void)parameter;
  for (;;) {
    serial_cli_tick();
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

static void web_service_task(void* parameter) {
  (void)parameter;
  ofe_task_health::registerCurrent();
  UBaseType_t applied_priority = uxTaskPriorityGet(nullptr);
  for (;;) {
    // HTTP and loopTask share core 1.  Running HTTP one priority above loopTask
    // lets a large /state JSON build pre-empt the control loop for hundreds of
    // milliseconds; that wall time then appears as a large Master loop-max spike.
    // Use the same priority as loopTask at all times. FreeRTOS time slicing keeps
    // the web UI responsive while guaranteeing that HTTP, MQTT and diagnostics
    // cannot monopolize the control core.
    UBaseType_t wanted_priority = 1;
    if (master_loop_task_handle) wanted_priority = uxTaskPriorityGet(master_loop_task_handle);
    if (wanted_priority != applied_priority) {
      vTaskPrioritySet(nullptr, wanted_priority);
      applied_priority = wanted_priority;
    }

    #if OFE_CRASH_DIAGNOSTICS_ENABLE
    heap_diag_set_context(HEAP_DIAG_CTX_WEB, "network_service");
    #endif
    wifi_service_tick();
    if (captive_active) dns.processNextRequest();
    #if OFE_CRASH_DIAGNOSTICS_ENABLE
    heap_diag_set_context(HEAP_DIAG_CTX_WEB, "http_service");
    #endif
    web.handleClient();
    #if OFE_CRASH_DIAGNOSTICS_ENABLE
    heap_diag_clear_context(HEAP_DIAG_CTX_WEB);
    #endif
    // Keep the HTTP server independent from MQTT. PubSubClient::connect(),
    // TLS handshakes, and retained Home-Assistant discovery publishes are
    // synchronous and can otherwise make the web UI feel frozen.
    vTaskDelay(pdMS_TO_TICKS(1));
  }
}
