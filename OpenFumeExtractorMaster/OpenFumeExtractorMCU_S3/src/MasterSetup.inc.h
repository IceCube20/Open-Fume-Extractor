#pragma once

// Master startup sequence. Keep ordering conservative: hardware, persisted state,
// web/MQTT tasks, initial scan, then route labels.
static void master_setup() {
  // setup() executes on Arduino's loop task. Keep its handle so auxiliary
  // tasks can yield priority to the real-time RS485 owner during module OTA.
  master_loop_task_handle = xTaskGetCurrentTaskHandle();
  ofe_keep_master_fw_signature();
  const bool led_task_started = ofe_status_leds.begin();
  rs485_link.setActivityCallback([]() { ofe_status_leds.pulseBusActivity(); });
  ofe_status_leds.setBusOnline(false);
  Serial.begin(115200);
  delay(500);
  const esp_reset_reason_t reset_reason = esp_reset_reason();
  node_diagnostics.begin(MASTER_FW_VERSION, esp_uid64());
  Serial.printf("[BOOT] reset=%s (%u)\n", ofe_reset::name(reset_reason), unsigned(reset_reason));
  Serial.printf("[LED] %s: %s\n", MASTER_MCU_MODEL, led_task_started ? "20 ms task / whole-frame RMT" : "loop fallback or LEDs disabled");
#if defined(CONFIG_IDF_TARGET_ESP32P4)
  Serial.printf("[P4 MCU] %s / %s / chip revision %u / RS485 RX=%d TX=%d\n",
    OFE_MASTER_BOARD_NAME, OFE_MASTER_CHIP_PROFILE, ESP.getChipRevision(), RS485_RX_PIN, RS485_TX_PIN);
#endif

  // Route large ordinary malloc/realloc allocations to PSRAM while keeping
  // smaller real-time/control allocations in internal DRAM.
  master_psram_total_at_boot = ESP.getPsramSize();
  if (psramFound() && master_psram_total_at_boot > 0) {
    heap_caps_malloc_extmem_enable(MASTER_EXTMEM_MALLOC_THRESHOLD);
    master_extmem_malloc_enabled = true;
    master_psram_free_after_policy = ESP.getFreePsram();

    Serial.print(F("[MEM] PSRAM malloc enabled >= "));
    Serial.print((unsigned long)MASTER_EXTMEM_MALLOC_THRESHOLD);
    Serial.print(F(" B | PSRAM "));
    Serial.print((unsigned long)(master_psram_total_at_boot / 1024UL));
    Serial.print(F(" KB total / "));
    Serial.print((unsigned long)(master_psram_free_after_policy / 1024UL));
    Serial.println(F(" KB free"));
  } else {
    master_extmem_malloc_enabled = false;
    master_psram_free_after_policy = 0;
    Serial.println(F("[MEM] PSRAM unavailable; using internal malloc policy"));
  }

#if WEB_ENABLE && OFE_WEB_HTTPS_ENABLE && defined(CONFIG_IDF_TARGET_ESP32P4)
  // Set the process-wide mbedTLS allocator before network/TLS workers start.
  if (!OfeWebTls::configureMemory()) Serial.println(F("[HTTPS] PSRAM TLS memory setup failed"));
#endif

  // ModuleRecord contains the Universal/Modbus descriptor cache. Allocate the
  // complete registry after PSRAM is ready instead of permanently consuming
  // tens of kilobytes of scarce internal DRAM.
  if (!registry.begin()) {
    Serial.println(F("[MEM] FATAL: module registry allocation failed"));
  } else {
    Serial.print(F("[MEM] Module registry "));
    Serial.print((unsigned long)(registry.storageBytes() / 1024UL));
    Serial.print(F(" KB in "));
    Serial.println(registry.usesPsram() ? F("PSRAM") : F("internal DRAM (fallback)"));
  }

#if WEB_ENABLE
  ui_config_load();
  if (developer_mode_enabled) heap_diag_enable();
#endif
  RS485.begin(RS485_BAUD, SERIAL_8N1, RS485_RX_PIN, RS485_TX_PIN);
  logic_fs_ready = LittleFS.begin(true);
  if (logic_fs_ready) {
    LittleFS.mkdir("/logic");
    logic_migrate_legacy_slots_to_fs();
  }
  logic_cache_reload_all();
#if defined(CONFIG_IDF_TARGET_ESP32P4)
  ofe_audio::clipsBegin(logic_fs_ready);
#endif

  Serial.println();
  Serial.print(MASTER_FW_NAME);
  Serial.print(" ");
  Serial.print(MASTER_FW_VERSION);
  Serial.println(" by IceCube20");
  Serial.print("RS485 @ ");
  Serial.println(RS485_BAUD);
#if WEB_ENABLE
  Serial.println(F("[CLI] ready. Type 'help' for commands. Auto monitor is off."));
  serial_cli_prompt();
#endif

  scheduler.begin();
  master_command_queue_begin();
  module_update_io_init();
  scheduler.setServiceCallback([]() {
    ofe_status_leds.setFirmwareUpdate(scheduler.firmwareUpdateActive()
#if WEB_ENABLE
      || master_update_active || master_update_restart_due_ms.load()
#endif
    );
  });
  scheduler.setMasterInfo(MASTER_FW_MAJOR, MASTER_FW_MINOR, MASTER_FW_PATCH, MASTER_MCU_MODEL, MASTER_FW_SUFFIX);
#if WEB_ENABLE
  recover_interrupted_backup_restore();
  load_control_settings();
  const uint8_t preferred_output_addr = MasterSettingsStore::loadPreferredOutput(master_prefs);
  scheduler.setPreferredOutputAddr(preferred_output_addr);
  load_module_snapshot();
#endif
#if WEB_ENABLE
  // Bring the web interface up before the initial RS485 scan. The scan can take
  // a while when modules are missing, rebooting, or when Universal/Modbus
  // descriptor reads need retries. With the web task running first, the update
  // page and status endpoint become reachable immediately after WiFi is ready.
  web_begin();
#if defined(CONFIG_IDF_TARGET_ESP32P4)
  ofe_usb::begin();
#endif
  // Keep HTTP off core 0. Core 0 is the WiFi/lwIP core on ESP32-S3;
  // long module OTA requests there can starve IDLE0 and trip the task WDT.
  // Keep HTTP at loopTask priority. Higher priority makes large /state builds
  // pre-empt the control loop and inflates loop-max latency. Equal-priority
  // time slicing keeps startup/status HTTP responsive without starving control.
  if (xTaskCreatePinnedToCore(web_service_task, "web-http", 8192, nullptr, 1, &web_service_task_handle, 1) != pdPASS) {
    // Keep the server usable even if a fragmented heap cannot provide the
    // auxiliary task stack. master_loop_tick() runs the same service inline
    // as a controlled fallback.
    web_service_task_handle = nullptr;
    Serial.println(F("[WEB] HTTP task allocation failed; using loop fallback"));
  }
  // MQTT is intentionally separate from HTTP. TLS handshakes, broker retries,
  // and Home Assistant discovery are synchronous in PubSubClient and must not
  // block web.handleClient(). Delay first MQTT connect a little so the page is
  // reachable directly after reboot.
  mqtt_next_connect_ms = millis() + 8000UL;
  // Only publishes cross cores. MQTT connects, callbacks, state building and
  // configuration remain owned by the original task and MqttConfigGuard.
  mqtt_start_publish_worker();
  xTaskCreatePinnedToCore(mqtt_service_task, "mqtt", 8192, nullptr, 1, &mqtt_service_task_handle, 1);
#endif
  scheduler.requestStartupScan();
#if WEB_ENABLE
  apply_module_labels();
  load_routing_config();
#endif
  crash_diag_start();
}
