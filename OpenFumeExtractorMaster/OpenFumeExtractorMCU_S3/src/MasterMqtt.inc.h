#pragma once
#include <mbedtls/sha256.h>
#include "JbcUsbHaCounters.h"
#include "JbcUsbHaControls.h"
#include "HaEntityIcons.h"
#include "MqttAvailabilityCache.h"
#include "MqttPublishWorker.h"

// Stagger module-state publishes across short MQTT service ticks. Publishing
// every module back-to-back created a periodic CPU/heap burst on the same core
// as loopTask.
static uint8_t mqtt_state_module_order[ModuleRegistry::MAX_MODULES] = {};
static uint64_t mqtt_state_module_uids[ModuleRegistry::MAX_MODULES] = {};
static uint8_t mqtt_state_module_count = 0;
static uint8_t mqtt_state_module_cursor = 0;
static uint32_t mqtt_state_module_last_ms = 0;
static bool mqtt_state_module_cycle_pending = false;
// Availability belongs to the connected session, even after config changes.
static String mqtt_session_topic_root;
static MqttAvailabilityCache mqtt_availability_cache;

static bool mqtt_publish_direct(const char* topic, const char* payload, bool retained) {
  if (!developer_mode_enabled || !mqtt_enabled) return mqtt_client.publish(topic, payload, retained);
  const uint32_t start_us = micros();
  const bool success = mqtt_client.publish(topic, payload, retained);
  const uint32_t elapsed_us = (uint32_t)(micros() - start_us);
  mqtt_perf_record(MqttPerfPhase::Publish, elapsed_us, payload ? strlen(payload) : 0, success);
  return success;
}

static MqttPublishWorker mqtt_publish_worker(mqtt_publish_direct);

static bool mqtt_publish_measured(const char* topic, const char* payload, bool retained) {
  MqttConfigGuard guard;
  if (!guard.locked()) return false;
  return mqtt_publish_worker.publish(topic, payload, retained);
}

static void mqtt_start_publish_worker() {
#if MASTER_MQTT_PUBLISH_CORE0
  static bool attempted = false;
  if (!mqtt_enabled || attempted) return;
  attempted = true;
  if (!mqtt_publish_worker.start()) {
    Serial.println(F("[MQTT] Core-0 publish worker unavailable; using original caller path"));
  }
  mqtt_publish_task_handle = mqtt_publish_worker.taskHandle();
#endif
}

static void mqtt_client_loop_measured() {
  MqttPerfScope timing(MqttPerfPhase::ClientLoop);
  mqtt_client.loop();
}

// MQTT/Home Assistant integration. Included from the master sketch so it can
// use the sketch-local static configuration while the main file stays readable.
static void mqtt_service_task(void* parameter) {
  (void)parameter;
  ofe_task_health::registerCurrent();
  for (;;) {
    bool needs_read = false;
    {
      MqttConfigGuard guard;
      if (guard.locked()) needs_read = mqtt_enabled || mqtt_client.connected();
    }
    // Never wait for the owner loop while holding the MQTT configuration lock:
    // the loop may itself be serving a configuration request in HTTP fallback.
    {
      MasterReadScope read(needs_read);
      {
        MqttConfigGuard guard;
        if (guard.locked() && read && (needs_read || (!mqtt_enabled && !mqtt_client.connected()))) mqtt_loop();
      }
    }
    vTaskDelay(pdMS_TO_TICKS(MASTER_MQTT_SERVICE_MS));
  }
}

static void ui_config_load() {
  master_prefs.begin(MasterSettingsStore::NS_CFG, false);
  String lang = master_prefs.getString(MasterSettingsStore::KEY_LANG, "de");
#if OFE_DEVELOPER_MODE_ENABLE
  developer_mode_enabled = master_prefs.getBool(MasterSettingsStore::KEY_DEV_MODE, false);
#else
  developer_mode_enabled = false;
  master_prefs.remove(MasterSettingsStore::KEY_DEV_MODE);
#endif
  master_prefs.end();
  if (lang != "en") lang = "de";
  lang.toCharArray(web_lang, sizeof(web_lang));
}

static bool developer_password_matches(const String& password) {
#if !OFE_DEVELOPER_MODE_ENABLE
  (void)password;
  return false;
#else
  const char* expected = OFE_DEVELOPER_PASSWORD_SHA256;
  if (!expected || strlen(expected) != 64) return false;
  uint8_t digest[32];
  mbedtls_sha256_context context;
  mbedtls_sha256_init(&context);
  mbedtls_sha256_starts(&context, 0);
  mbedtls_sha256_update(&context, reinterpret_cast<const unsigned char*>(password.c_str()), password.length());
  mbedtls_sha256_finish(&context, digest);
  mbedtls_sha256_free(&context);
  static const char hex[] = "0123456789abcdef";
  uint8_t diff = 0;
  for (uint8_t i = 0; i < sizeof(digest); ++i) {
    diff |= (uint8_t)(hex[digest[i] >> 4] ^ expected[i * 2]);
    diff |= (uint8_t)(hex[digest[i] & 0x0F] ^ expected[i * 2 + 1]);
  }
  return diff == 0;
#endif
}

static bool developer_override_active() {
#if OFE_DEVELOPER_MODE_ENABLE
  return developer_mode_enabled;
#else
  return false;
#endif
}

static void web_handle_state() {
  if (master_ethernet_ready() && web.arg("lan_activity")=="1") master_ethernet_activity().sample(millis(),true);
  const bool include_universal_descriptor = web.hasArg("desc") && web.arg("desc") == "1";
  const bool include_heap_diag = developer_mode_enabled;
  heap_diag_set_context(HEAP_DIAG_CTX_WEB, include_universal_descriptor ? "state+descriptor" : "state");
  heap_diag_sample("state_begin");
  OfePsramTextBuffer& payload = web_state_json_buffer;
  const bool include_ha = web.hasArg("ha") && web.arg("ha") == "1";
  HttpPerfScope build(include_ha ? HttpPerfPhase::HaBuild : HttpPerfPhase::StatusBuild);
  const bool state_ok = build_state_json(payload, include_universal_descriptor, include_heap_diag, include_ha);
  build.finish(state_ok ? payload.length() : 0);
  heap_diag_sample("state_built");
  HttpPerfScope send(include_ha ? HttpPerfPhase::HaSend : HttpPerfPhase::StatusSend);
  if (!state_ok || payload.empty()) {
    web.send(503, "application/json", "{\"error\":\"state buffer allocation failed\"}");
  } else {
    // WebServer::send(const char*) would first copy the whole payload into an
    // Arduino String. Send only the small header as String, then write the
    // explicit PSRAM body directly to the client.
    web.setContentLength(payload.length());
    web.send(200, "application/json", "");
    web.sendContent(payload.c_str(), payload.length());
    web.setContentLength(CONTENT_LENGTH_NOT_SET);
  }
  send.finish();
  heap_diag_sample("state_sent");
  heap_diag_clear_context(HEAP_DIAG_CTX_WEB);
}

static void web_handle_descriptors() {
  MasterReadScope read;
  if (!read) { web.send(503, "application/json", "{\"error\":\"status snapshot unavailable\"}"); return; }
  // Small static-metadata endpoint used by the status page when descriptor CRCs
  // change. The old UI fetched /state?desc=1, rebuilding the entire large live
  // state a second time just to obtain these strings.
  heap_diag_set_context(HEAP_DIAG_CTX_WEB, "descriptors");
  static OfePsramTextBuffer external;
  OfePsramTextBuffer temporary;
  OfePsramTextBuffer* target = &temporary;
  if (master_extmem_malloc_enabled && external.reservePsram(32768)) target = &external;
  else temporary.reserveInternal(12000);
  OfePsramTextBuffer& json = *target;
  json.clear();
  json += "{\"modules\":[";
  bool first = true;
  for (uint8_t i = 0; i < master_read_registry().count(); ++i) {
    const ModuleRecord& m = master_read_registry().at(i);
    if (!(m.caps & CAP_DESCRIPTOR)) continue;
    if (!first) json += ',';
    first = false;
    json += "{\"addr\":"; json += m.addr;
    json += ",\"caps\":"; json += m.caps;
    json += ",\"universal_descriptor_valid\":"; json += m.universal_descriptor_valid ? "true" : "false";
    json += ",\"universal_descriptor_crc\":"; json += m.universal_descriptor_crc;
    json += ",\"universal_descriptor\":\"";
    if (m.universal_descriptor_valid) json.appendJsonEscaped(m.universal_descriptor);
    json += "\"}";
  }
  json += "]}";
  if (!json.ok() || json.empty()) {
    web.send(503, "application/json", "{\"error\":\"descriptor buffer unavailable\"}");
  } else {
    web.setContentLength(json.length());
    web.send(200, "application/json", "");
    web.sendContent(json.c_str(), json.length());
    web.setContentLength(CONTENT_LENGTH_NOT_SET);
  }
  heap_diag_clear_context(HEAP_DIAG_CTX_WEB);
}

static void web_handle_led_state() {
  MasterReadScope read;
  if (!read) { web.send(503, "application/json", "{\"error\":\"status snapshot unavailable\"}"); return; }
  // High-rate LED snapshot, independent of the bulk module status. Keep this
  // separate from /state so LED responsiveness does not
  // multiply the large status JSON allocations.
  String json;
#if defined(CONFIG_IDF_TARGET_ESP32P4)
  json.reserve(480 + master_read_registry().count() * 88);
#else
  json.reserve(256 + master_read_registry().count() * 72);
#endif
  json += "{\"uptime_ms\":"; json += millis();
  json += ",\"developer_mode\":"; json += developer_mode_enabled ? "true" : "false";
  json += ",\"enabled\":"; json += status_led_enabled ? "true" : "false";
  json += ",\"master_ofe\":"; json += (uint8_t)ofe_status_leds.busEvent();
  json += ",\"master_evt\":"; json += (uint8_t)ofe_status_leds.moduleEvent();
  json += ",\"master_eco\":"; json += ofe_status_leds.ecoMode() ? "true" : "false";
#if defined(CONFIG_IDF_TARGET_ESP32P4)
  if (web.arg("lan_activity")=="1") {
    const auto lan=master_ethernet_activity().sample(millis(),master_ethernet_ready());
    json += ",\"ethernet_link\":";json += lan.link ? "true" : "false";
    json += ",\"ethernet_activity_available\":";json += lan.available ? "true" : "false";
    json += ",\"ethernet_activity_sample_ms\":";json += lan.sample_ms;
    char history[17];snprintf(history,sizeof(history),"%016llX",(unsigned long long)lan.recent);
    json += ",\"ethernet_activity_history\":\"";json += history;json += '"';
  }
#endif
  json += ",\"modules\":[";
  for (uint8_t i = 0; i < master_read_registry().count(); ++i) {
    const ModuleRecord& m = master_read_registry().at(i);
    if (i) json += ',';
    const bool ota_target = master_read_scheduler().moduleFirmwareUpdateActive() && master_read_scheduler().moduleFirmwareUpdateTarget() == m.addr;
    json += "{\"addr\":"; json += m.addr;
    json += ",\"online\":"; json += m.online ? "true" : "false";
    json += ",\"valid\":"; json += (m.led_status_valid || ota_target) ? "true" : "false";
    json += ",\"ofe\":"; json += m.led_ofe_event;
    json += ",\"evt\":"; json += ota_target ? (uint8_t)OFE_LED_EVENT_FW_UPDATE : module_effective_led_event(m);
    json += ",\"eco\":"; json += m.eco_mode ? "true" : "false";
    json += '}';
  }
  json += "]}";
  web.send(200, "application/json", json);
}
static void web_handle_developer_mode() {
#if !OFE_DEVELOPER_MODE_ENABLE
  web.send(404, "text/plain; charset=utf-8", "Not found");
  return;
#else
  if (!web.hasArg("enabled")) {
    web.send(400, "text/plain; charset=utf-8", "missing enabled");
    return;
  }
  const bool enabled = web.arg("enabled") == "1" || web.arg("enabled") == "true";
  if (enabled && !developer_password_matches(web.arg("password"))) {
    web.send(403, "text/plain; charset=utf-8", web_is_german() ? "Falsches Entwicklerpasswort" : "Wrong developer password");
    return;
  }
  developer_mode_enabled = enabled;
  if (!enabled) master_display_wifi.setTimingEnabled(false);
  Preferences prefs;
  prefs.begin(MasterSettingsStore::NS_CFG, false);
  prefs.putBool(MasterSettingsStore::KEY_DEV_MODE, enabled);
  prefs.end();
  if (enabled) heap_diag_enable();
  web.send(200, "application/json", enabled ? "{\"ok\":true,\"enabled\":true}" : "{\"ok\":true,\"enabled\":false}");
#endif
}
static String mqtt_topic_path(const char* leaf) {
  String base = mqtt_normalized_base_topic(mqtt_base_topic);
  base += "/";
  base += leaf;
  return base;
}

static String mqtt_discovery_topic(const char* component, const char* object, const char* suffix) {
  String prefix = mqtt_discovery_prefix;
  prefix.trim();
  while (prefix.endsWith("/")) prefix.remove(prefix.length() - 1);
  if (!prefix.length()) prefix = "homeassistant";
  String topic = prefix;
  topic += "/";
  topic += component;
  topic += "/";
  topic += object;
  topic += "/";
  topic += suffix;
  topic += "/config";
  return topic;
}


// ---------------------------------------------------------------------------
// Home Assistant module discovery manifest
//
// Older firmware deleted every possible entity for every unused address after
// each scan (and repeated the sweep three times). That could generate well over
// 100k retained MQTT delete publishes even when nothing had changed.
//
// v1.7.40 records only the module discovery entities that it actually intends
// to publish. The previous manifest stays in NVS until all stale entries have
// been deleted successfully. A scan with no entity/address changes therefore
// schedules zero retained deletes.
// ---------------------------------------------------------------------------

static const uint32_t MQTT_HA_MANIFEST_MAGIC = 0x4F464548UL; // "OFEH"
static const uint8_t MQTT_HA_MANIFEST_VERSION = 1;
static const uint8_t MQTT_HA_MANIFEST_MAX_ENTITIES = 192;

enum MqttManifestComponent : uint8_t {
  MQTT_MAN_COMP_NONE = 0,
  MQTT_MAN_COMP_SENSOR = 1,
  MQTT_MAN_COMP_BINARY_SENSOR = 2,
  MQTT_MAN_COMP_SWITCH = 3,
  MQTT_MAN_COMP_NUMBER = 4,
  MQTT_MAN_COMP_SELECT = 5,
  MQTT_MAN_COMP_BUTTON = 6,
  MQTT_MAN_COMP_TEXT = 7,
};

enum MqttManifestEntityKind : uint8_t {
  MQTT_MAN_ENTITY_STATIC = 0,
  MQTT_MAN_ENTITY_DYNAMIC = 1,
  MQTT_MAN_ENTITY_COUNTER_P1 = 2,
  MQTT_MAN_ENTITY_COUNTER_P4 = 5,
  MQTT_MAN_ENTITY_JBC_CONTROL = 6,
};

struct MqttManifestEntity {
  uint8_t component = 0;
  uint8_t kind = 0;
  uint8_t key = 0;
};

struct MqttManifestModule {
  uint8_t addr = 0;
  uint8_t entity_count = 0;
  MqttManifestEntity entities[MQTT_HA_MANIFEST_MAX_ENTITIES];
};

struct MqttDiscoveryManifest {
  uint32_t magic = MQTT_HA_MANIFEST_MAGIC;
  uint16_t struct_size = 0;
  uint8_t version = MQTT_HA_MANIFEST_VERSION;
  uint8_t module_count = 0;
  char discovery_prefix[33] = {0};
  char device_id[40] = {0};
  char base_topic[65] = {0};
  MqttManifestModule modules[ModuleRegistry::MAX_MODULES];
};

static MqttDiscoveryManifest* mqtt_manifest_previous = nullptr;
static MqttDiscoveryManifest* mqtt_manifest_current = nullptr;
static bool mqtt_manifest_load_attempted = false;
static bool mqtt_manifest_previous_valid = false;
static bool mqtt_manifest_capture_active = false;

static bool mqtt_manifest_cleanup_active = false;
static uint8_t mqtt_manifest_cleanup_module = 0;
static uint8_t mqtt_manifest_cleanup_entity = 0;
static uint8_t mqtt_manifest_cleanup_stage = 0;

static uint32_t mqtt_manifest_seed_total = 0;
static uint32_t mqtt_manifest_save_total = 0;
static uint32_t mqtt_manifest_cleanup_cycles = 0;
static uint32_t mqtt_manifest_delete_total = 0;
static uint32_t mqtt_manifest_delete_failed = 0;
static uint32_t mqtt_manifest_untracked_total = 0;
static uint32_t mqtt_manifest_last_stale_count = 0;
static uint32_t mqtt_manifest_last_delete_count = 0;

static void* mqtt_manifest_alloc(size_t bytes) {
  void* p = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!p) p = heap_caps_malloc(bytes, MALLOC_CAP_8BIT);
  if (p) memset(p, 0, bytes);
  return p;
}

static bool mqtt_manifest_ensure_storage() {
  if (!mqtt_manifest_previous) {
    mqtt_manifest_previous =
      static_cast<MqttDiscoveryManifest*>(mqtt_manifest_alloc(sizeof(MqttDiscoveryManifest)));
  }
  if (!mqtt_manifest_current) {
    mqtt_manifest_current =
      static_cast<MqttDiscoveryManifest*>(mqtt_manifest_alloc(sizeof(MqttDiscoveryManifest)));
  }
  return mqtt_manifest_previous && mqtt_manifest_current;
}

static void mqtt_normalize_topic_root(
    const char* source,
    const char* fallback,
    char* out,
    size_t out_len) {
  if (!out || !out_len) return;
  String value = source ? String(source) : String();
  value.trim();
  while (value.endsWith("/")) value.remove(value.length() - 1);
  if (!value.length()) value = fallback;
  value.toCharArray(out, out_len);
}

static void mqtt_manifest_fill_namespace(MqttDiscoveryManifest& manifest) {
  mqtt_normalize_topic_root(
    mqtt_discovery_prefix, "homeassistant",
    manifest.discovery_prefix, sizeof(manifest.discovery_prefix));
  mqtt_normalized_base_topic(mqtt_base_topic).toCharArray(manifest.base_topic, sizeof(manifest.base_topic));
  strncpy(manifest.device_id, master_device_id, sizeof(manifest.device_id) - 1);
  manifest.device_id[sizeof(manifest.device_id) - 1] = 0;
}

static bool mqtt_manifest_valid(const MqttDiscoveryManifest& manifest) {
  if (manifest.magic != MQTT_HA_MANIFEST_MAGIC) return false;
  if (manifest.version != MQTT_HA_MANIFEST_VERSION) return false;
  if (manifest.struct_size != sizeof(MqttDiscoveryManifest)) return false;
  if (manifest.module_count > ModuleRegistry::MAX_MODULES) return false;
  for (uint8_t i = 0; i < manifest.module_count; ++i) {
    if (!manifest.modules[i].addr) return false;
    if (manifest.modules[i].entity_count > MQTT_HA_MANIFEST_MAX_ENTITIES) return false;
  }
  return true;
}

static bool mqtt_manifest_migrate(const uint8_t* data, size_t length, MqttDiscoveryManifest& output) {
  const size_t header_size = offsetof(MqttDiscoveryManifest, modules);
  if (!data || length < header_size) return false;
  // Capacity is not part of the saved schema. Recognize both MCU capacities
  // and the original entity stride so retained discovery can still be cleaned.
  const size_t capacities[] = {16, 32};
  const size_t entity_capacities[] = {72, MQTT_HA_MANIFEST_MAX_ENTITIES};
  for (const size_t slots : capacities) {
    for (const size_t entities : entity_capacities) {
      const size_t stride = 2U + entities * sizeof(MqttManifestEntity);
      const size_t stored_size = (header_size + stride * slots + 3U) & ~size_t(3U);
      if (length != stored_size) continue;
      memset(&output, 0, sizeof(output));
      memcpy(&output, data, header_size);
      if (output.struct_size != stored_size || output.module_count > slots ||
          output.module_count > ModuleRegistry::MAX_MODULES) return false;
      for (uint8_t i = 0; i < output.module_count; ++i) {
        const uint8_t* module = data + header_size + i * stride;
        if (!module[0] || module[1] > entities) return false;
        memcpy(&output.modules[i], module, stride);
      }
      output.struct_size = sizeof(output);
      return mqtt_manifest_valid(output);
    }
  }
  return false;
}

static void mqtt_manifest_load_once() {
  if (mqtt_manifest_load_attempted) return;
  mqtt_manifest_load_attempted = true;
  if (!mqtt_manifest_ensure_storage()) return;

  Preferences prefs;
  if (!prefs.begin("mqtt-ha", true)) return;
  const size_t stored_len = prefs.getBytesLength("manifest");
  if (stored_len == sizeof(MqttDiscoveryManifest)) {
    const size_t got = prefs.getBytes(
      "manifest", mqtt_manifest_previous, sizeof(MqttDiscoveryManifest));
    mqtt_manifest_previous_valid =
      got == sizeof(MqttDiscoveryManifest) &&
      mqtt_manifest_valid(*mqtt_manifest_previous);
  } else {
    // Bound allocation before accepting any previous layout.
    if (stored_len >= offsetof(MqttDiscoveryManifest, modules) &&
        stored_len <= sizeof(MqttDiscoveryManifest)) {
      uint8_t* old = static_cast<uint8_t*>(mqtt_manifest_alloc(stored_len));
      if (old && prefs.getBytes("manifest", old, stored_len) == stored_len) {
        mqtt_manifest_previous_valid = mqtt_manifest_migrate(old, stored_len, *mqtt_manifest_previous);
      }
      free(old);
    }
  }
  prefs.end();

  if (!mqtt_manifest_previous_valid) {
    memset(mqtt_manifest_previous, 0, sizeof(MqttDiscoveryManifest));
  }
}

static bool mqtt_manifest_save_current() {
  if (!mqtt_manifest_current || !mqtt_manifest_valid(*mqtt_manifest_current)) return false;

  // If the intended entity set is byte-identical, do not burn an unnecessary
  // NVS write just because discovery was republished after reconnect.
  if (mqtt_manifest_previous_valid &&
      memcmp(
        mqtt_manifest_previous,
        mqtt_manifest_current,
        sizeof(MqttDiscoveryManifest)) == 0) {
    return true;
  }

  Preferences prefs;
  if (!prefs.begin("mqtt-ha", false)) return false;
  const size_t written = prefs.putBytes(
    "manifest", mqtt_manifest_current, sizeof(MqttDiscoveryManifest));
  prefs.end();
  if (written != sizeof(MqttDiscoveryManifest)) return false;

  memcpy(
    mqtt_manifest_previous,
    mqtt_manifest_current,
    sizeof(MqttDiscoveryManifest));
  mqtt_manifest_previous_valid = true;
  ++mqtt_manifest_save_total;
  return true;
}

static uint8_t mqtt_manifest_component_code(const char* component) {
  if (!component) return MQTT_MAN_COMP_NONE;
  if (!strcmp(component, "sensor")) return MQTT_MAN_COMP_SENSOR;
  if (!strcmp(component, "binary_sensor")) return MQTT_MAN_COMP_BINARY_SENSOR;
  if (!strcmp(component, "switch")) return MQTT_MAN_COMP_SWITCH;
  if (!strcmp(component, "number")) return MQTT_MAN_COMP_NUMBER;
  if (!strcmp(component, "select")) return MQTT_MAN_COMP_SELECT;
  if (!strcmp(component, "button")) return MQTT_MAN_COMP_BUTTON;
  if (!strcmp(component, "text")) return MQTT_MAN_COMP_TEXT;
  return MQTT_MAN_COMP_NONE;
}

static const char* mqtt_manifest_component_text(uint8_t component) {
  switch (component) {
    case MQTT_MAN_COMP_SENSOR: return "sensor";
    case MQTT_MAN_COMP_BINARY_SENSOR: return "binary_sensor";
    case MQTT_MAN_COMP_SWITCH: return "switch";
    case MQTT_MAN_COMP_NUMBER: return "number";
    case MQTT_MAN_COMP_SELECT: return "select";
    case MQTT_MAN_COMP_BUTTON: return "button";
    case MQTT_MAN_COMP_TEXT: return "text";
    default: return nullptr;
  }
}

// Static suffixes used by mqtt_publish_module_discovery(). Dynamic universal
// entities are stored by their numeric entity id instead.
static uint8_t mqtt_manifest_static_key(const char* suffix) {
  if (!suffix) return 0;
  static const char* keys[] = {
    nullptr,
    "online", "jbc_link", "work", "stand", "in1", "in2", "weller_link",
    "firmware", "cpu", "heap", "uptime", "station", "device_id", "rpm",
    "fault", "filter", "filter_runtime", "filter_time",
    "out1", "out2", "relay_fan", "fan", "light",
    "power", "speed", "brightness", "language", "theme", "screensaver",
    // JBC USB core telemetry. Append-only: stored manifest numeric keys from
    // older releases must keep their meaning.
    "jbc_model", "jbc_family", "jbc_station_error", "jbc_connect_mode",
    "jbc_p1_state", "jbc_p1_error", "jbc_p1_temp_c", "jbc_p1_set_temp_c", "jbc_p1_power_permille", "jbc_p1_flow_permille",
    "jbc_p2_state", "jbc_p2_error", "jbc_p2_temp_c", "jbc_p2_set_temp_c", "jbc_p2_power_permille", "jbc_p2_flow_permille",
    "jbc_p3_state", "jbc_p3_error", "jbc_p3_temp_c", "jbc_p3_set_temp_c", "jbc_p3_power_permille", "jbc_p3_flow_permille",
    "jbc_p4_state", "jbc_p4_error", "jbc_p4_temp_c", "jbc_p4_set_temp_c", "jbc_p4_power_permille", "jbc_p4_flow_permille",
    "jbc_cleaner_mode", "jbc_motors", "jbc_door",
    "jbc_tc1_temp_c", "jbc_tc2_temp_c", "jbc_tc3_temp_c", "jbc_tc4_temp_c",
    "jbc_heater", "jbc_selected_power", "jbc_active_zones",
    "jbc_suction_level", "jbc_continuous", "jbc_intake_work", "jbc_intake_stand",
    "jbc_feeding", "jbc_program", "jbc_speed", "jbc_length", "jbc_tool_enabled",
    // v2 friendly tool entities. Append only.
    "jbc_p1_tool", "jbc_p2_tool", "jbc_p3_tool", "jbc_p4_tool",
    // JBC USB class-specific timers. Append only.
    "jbc_p1_future_mode", "jbc_p1_transition_countdown_s", "jbc_p1_time_to_stop_ds",
    "jbc_p2_future_mode", "jbc_p2_transition_countdown_s", "jbc_p2_time_to_stop_ds",
    "jbc_p3_future_mode", "jbc_p3_transition_countdown_s", "jbc_p3_time_to_stop_ds",
    "jbc_p4_future_mode", "jbc_p4_transition_countdown_s", "jbc_p4_time_to_stop_ds",
    "jbc_time_to_stop",
    // Fan/IO Pro filter telemetry. Append only.
    "filter_saturation", "filter_pressure", "filter_mode", "filter_lifetime", "filter_remaining",
    "heap_min", "loop_max", "eco", "transport", "reboot", "serial_number",
    "jbc_station_name", "jbc_port_count", "jbc_p1_set_flow_permille", "jbc_p2_set_flow_permille",
    "jbc_p3_set_flow_permille", "jbc_p4_set_flow_permille", "jbc_tc1_set_temp_c", "jbc_tc2_set_temp_c",
    "jbc_tc3_set_temp_c", "jbc_tc4_set_temp_c", "reset_filter", "filter_interval",
    "backlight_mode", "backlight_timeout", "backlight_on",
    "locate", "connection_warnings", "rotation"
  };
  for (uint8_t i = 1; i < sizeof(keys) / sizeof(keys[0]); ++i) {
    if (!strcmp(keys[i], suffix)) return i;
  }
  return 0;
}

static const char* mqtt_manifest_static_suffix(uint8_t key) {
  static const char* keys[] = {
    nullptr,
    "online", "jbc_link", "work", "stand", "in1", "in2", "weller_link",
    "firmware", "cpu", "heap", "uptime", "station", "device_id", "rpm",
    "fault", "filter", "filter_runtime", "filter_time",
    "out1", "out2", "relay_fan", "fan", "light",
    "power", "speed", "brightness", "language", "theme", "screensaver",
    // JBC USB core telemetry. Append-only: stored manifest numeric keys from
    // older releases must keep their meaning.
    "jbc_model", "jbc_family", "jbc_station_error", "jbc_connect_mode",
    "jbc_p1_state", "jbc_p1_error", "jbc_p1_temp_c", "jbc_p1_set_temp_c", "jbc_p1_power_permille", "jbc_p1_flow_permille",
    "jbc_p2_state", "jbc_p2_error", "jbc_p2_temp_c", "jbc_p2_set_temp_c", "jbc_p2_power_permille", "jbc_p2_flow_permille",
    "jbc_p3_state", "jbc_p3_error", "jbc_p3_temp_c", "jbc_p3_set_temp_c", "jbc_p3_power_permille", "jbc_p3_flow_permille",
    "jbc_p4_state", "jbc_p4_error", "jbc_p4_temp_c", "jbc_p4_set_temp_c", "jbc_p4_power_permille", "jbc_p4_flow_permille",
    "jbc_cleaner_mode", "jbc_motors", "jbc_door",
    "jbc_tc1_temp_c", "jbc_tc2_temp_c", "jbc_tc3_temp_c", "jbc_tc4_temp_c",
    "jbc_heater", "jbc_selected_power", "jbc_active_zones",
    "jbc_suction_level", "jbc_continuous", "jbc_intake_work", "jbc_intake_stand",
    "jbc_feeding", "jbc_program", "jbc_speed", "jbc_length", "jbc_tool_enabled",
    // v2 friendly tool entities. Append only.
    "jbc_p1_tool", "jbc_p2_tool", "jbc_p3_tool", "jbc_p4_tool",
    // JBC USB class-specific timers. Append only.
    "jbc_p1_future_mode", "jbc_p1_transition_countdown_s", "jbc_p1_time_to_stop_ds",
    "jbc_p2_future_mode", "jbc_p2_transition_countdown_s", "jbc_p2_time_to_stop_ds",
    "jbc_p3_future_mode", "jbc_p3_transition_countdown_s", "jbc_p3_time_to_stop_ds",
    "jbc_p4_future_mode", "jbc_p4_transition_countdown_s", "jbc_p4_time_to_stop_ds",
    "jbc_time_to_stop",
    // Fan/IO Pro filter telemetry. Append only.
    "filter_saturation", "filter_pressure", "filter_mode", "filter_lifetime", "filter_remaining",
    "heap_min", "loop_max", "eco", "transport", "reboot", "serial_number",
    "jbc_station_name", "jbc_port_count", "jbc_p1_set_flow_permille", "jbc_p2_set_flow_permille",
    "jbc_p3_set_flow_permille", "jbc_p4_set_flow_permille", "jbc_tc1_set_temp_c", "jbc_tc2_set_temp_c",
    "jbc_tc3_set_temp_c", "jbc_tc4_set_temp_c", "reset_filter", "filter_interval",
    "backlight_mode", "backlight_timeout", "backlight_on",
    "locate", "connection_warnings", "rotation"
  };
  return key < sizeof(keys) / sizeof(keys[0]) ? keys[key] : nullptr;
}

static bool mqtt_manifest_encode_entity(
    const char* component,
    const char* suffix,
    MqttManifestEntity& entity) {
  entity = MqttManifestEntity();
  entity.component = mqtt_manifest_component_code(component);
  if (!entity.component || !suffix || !suffix[0]) return false;
  if (!strncmp(suffix, "jbc_cfg_", 8)) {
    char* end = nullptr;
    const unsigned long id = strtoul(suffix + 8, &end, 10);
    if (end != suffix + 8 && !*end && id < HA_JBC_CONTROL_COUNT) {
      entity.kind = MQTT_MAN_ENTITY_JBC_CONTROL; entity.key = id; return true;
    }
    return false;
  }

  if (!strncmp(suffix, "entity_", 7)) {
    char* end = nullptr;
    const unsigned long id = strtoul(suffix + 7, &end, 10);
    if (end && *end == 0 && id >= 20UL && id <= 255UL) {
      entity.kind = MQTT_MAN_ENTITY_DYNAMIC;
      entity.key = (uint8_t)id;
      return true;
    }
  }

  if (!strncmp(suffix, "jbc_p", 5) && suffix[5] >= '1' && suffix[5] <= '4' && suffix[6] == '_') {
    for (size_t i = 0; i < HA_JBC_COUNTER_COUNT; ++i) {
      if (!strcmp(suffix + 7, HA_JBC_COUNTERS[i].key)) {
        entity.kind = MQTT_MAN_ENTITY_COUNTER_P1 + suffix[5] - '1';
        entity.key = i;
        return true;
      }
    }
  }
  entity.kind = MQTT_MAN_ENTITY_STATIC;
  entity.key = mqtt_manifest_static_key(suffix);
  return entity.key != 0;
}

static bool mqtt_manifest_entity_equal(
    const MqttManifestEntity& a,
    const MqttManifestEntity& b) {
  return a.component == b.component && a.kind == b.kind && a.key == b.key;
}

static MqttManifestModule* mqtt_manifest_find_module(
    MqttDiscoveryManifest& manifest,
    uint8_t addr) {
  for (uint8_t i = 0; i < manifest.module_count; ++i) {
    if (manifest.modules[i].addr == addr) return &manifest.modules[i];
  }
  return nullptr;
}

static const MqttManifestModule* mqtt_manifest_find_module_const(
    const MqttDiscoveryManifest& manifest,
    uint8_t addr) {
  for (uint8_t i = 0; i < manifest.module_count; ++i) {
    if (manifest.modules[i].addr == addr) return &manifest.modules[i];
  }
  return nullptr;
}

static MqttManifestModule* mqtt_manifest_note_module(uint8_t addr) {
  if (!mqtt_manifest_capture_active || !mqtt_manifest_current || !addr) return nullptr;
  if (MqttManifestModule* existing =
        mqtt_manifest_find_module(*mqtt_manifest_current, addr)) {
    return existing;
  }
  if (mqtt_manifest_current->module_count >= ModuleRegistry::MAX_MODULES) return nullptr;

  MqttManifestModule& module =
    mqtt_manifest_current->modules[mqtt_manifest_current->module_count++];
  memset(&module, 0, sizeof(module));
  module.addr = addr;
  return &module;
}

static void mqtt_manifest_note_entity(
    uint8_t addr,
    const char* component,
    const char* suffix) {
  if (!mqtt_manifest_capture_active) return;

  MqttManifestEntity entity;
  if (!mqtt_manifest_encode_entity(component, suffix, entity)) {
    ++mqtt_manifest_untracked_total;
    return;
  }

  MqttManifestModule* module = mqtt_manifest_note_module(addr);
  if (!module) {
    ++mqtt_manifest_untracked_total;
    return;
  }

  for (uint8_t i = 0; i < module->entity_count; ++i) {
    if (mqtt_manifest_entity_equal(module->entities[i], entity)) return;
  }

  if (module->entity_count >= MQTT_HA_MANIFEST_MAX_ENTITIES) {
    ++mqtt_manifest_untracked_total;
    return;
  }
  module->entities[module->entity_count++] = entity;
}

static bool mqtt_manifest_module_contains(
    const MqttManifestModule* module,
    const MqttManifestEntity& entity) {
  if (!module) return false;
  for (uint8_t i = 0; i < module->entity_count; ++i) {
    if (mqtt_manifest_entity_equal(module->entities[i], entity)) return true;
  }
  return false;
}

static void mqtt_manifest_begin_capture() {
  mqtt_manifest_load_once();
  if (!mqtt_manifest_ensure_storage()) return;

  memset(mqtt_manifest_current, 0, sizeof(MqttDiscoveryManifest));
  mqtt_manifest_current->magic = MQTT_HA_MANIFEST_MAGIC;
  mqtt_manifest_current->struct_size = sizeof(MqttDiscoveryManifest);
  mqtt_manifest_current->version = MQTT_HA_MANIFEST_VERSION;
  mqtt_manifest_fill_namespace(*mqtt_manifest_current);
  mqtt_manifest_capture_active = true;
}

static String mqtt_discovery_topic_for_namespace(
    const char* prefix,
    const char* component,
    const char* object,
    const char* suffix) {
  String topic = prefix && prefix[0] ? String(prefix) : String("homeassistant");
  topic += '/';
  topic += component;
  topic += '/';
  topic += object;
  topic += '/';
  topic += suffix;
  topic += F("/config");
  return topic;
}

static String mqtt_topic_for_base_namespace(
    const char* base,
    uint8_t addr,
    const char* leaf) {
  String topic = base && base[0] ? String(base) : String("open-fume-extractor");
  char path[40];
  snprintf(path, sizeof(path), "/module/%02X/%s", addr, leaf);
  topic += path;
  return topic;
}

static bool mqtt_manifest_clear_discovery_entity(
    const MqttDiscoveryManifest& old_manifest,
    uint8_t addr,
    const MqttManifestEntity& entity) {
  const char* component = mqtt_manifest_component_text(entity.component);
  if (!component) return true;

  char suffix[80];
  if (entity.kind == MQTT_MAN_ENTITY_DYNAMIC) {
    snprintf(suffix, sizeof(suffix), "entity_%u", entity.key);
  } else if (entity.kind == MQTT_MAN_ENTITY_JBC_CONTROL) {
    snprintf(suffix, sizeof(suffix), "jbc_cfg_%u", entity.key);
  } else if (entity.kind >= MQTT_MAN_ENTITY_COUNTER_P1 && entity.kind <= MQTT_MAN_ENTITY_COUNTER_P4) {
    if (entity.key >= HA_JBC_COUNTER_COUNT) return true;
    snprintf(suffix, sizeof(suffix), "jbc_p%u_%s", entity.kind - MQTT_MAN_ENTITY_COUNTER_P1 + 1U, HA_JBC_COUNTERS[entity.key].key);
  } else {
    const char* static_suffix = mqtt_manifest_static_suffix(entity.key);
    if (!static_suffix) return true;
    strncpy(suffix, static_suffix, sizeof(suffix) - 1);
    suffix[sizeof(suffix) - 1] = 0;
  }

  char full_suffix[96];
  snprintf(full_suffix, sizeof(full_suffix), "mod_%02X_%s", addr, suffix);
  const String topic = mqtt_discovery_topic_for_namespace(
    old_manifest.discovery_prefix,
    component,
    old_manifest.device_id,
    full_suffix);

  if (!mqtt_publish_measured(topic.c_str(), "", true)) {
    ++mqtt_manifest_delete_failed;
    return false;
  }

  ++mqtt_manifest_delete_total;
  ++mqtt_manifest_last_delete_count;
  return true;
}

static bool mqtt_manifest_clear_old_module_value(
    const MqttDiscoveryManifest& old_manifest,
    uint8_t addr,
    const char* leaf) {
  // The old factory root may still be in use by another MCU. Its retained
  // state/status do not belong exclusively to this device.
  if (mqtt_legacy_shared_root(old_manifest.base_topic)) return true;
  if (mqtt_factory_topic_root(old_manifest.base_topic) &&
      !(String(old_manifest.base_topic) == mqtt_normalized_base_topic(old_manifest.base_topic))) return true;
  const String topic = mqtt_topic_for_base_namespace(
    old_manifest.base_topic, addr, leaf);
  if (!mqtt_publish_measured(topic.c_str(), "", true)) {
    ++mqtt_manifest_delete_failed;
    return false;
  }
  ++mqtt_manifest_delete_total;
  ++mqtt_manifest_last_delete_count;
  return true;
}

static uint32_t mqtt_manifest_count_stale_entities() {
  if (!mqtt_manifest_previous_valid ||
      !mqtt_manifest_previous ||
      !mqtt_manifest_current) return 0;

  uint32_t stale = 0;
  const bool base_changed =
    strcmp(
      mqtt_manifest_previous->base_topic,
      mqtt_manifest_current->base_topic) != 0;

  for (uint8_t mi = 0; mi < mqtt_manifest_previous->module_count; ++mi) {
    const MqttManifestModule& old_module =
      mqtt_manifest_previous->modules[mi];
    const MqttManifestModule* current_module =
      mqtt_manifest_find_module_const(*mqtt_manifest_current, old_module.addr);

    for (uint8_t ei = 0; ei < old_module.entity_count; ++ei) {
      if (!mqtt_manifest_module_contains(current_module, old_module.entities[ei])) {
        ++stale;
      }
    }

    // If an address vanished from the registry completely, its old retained
    // module state/status can be deleted too. Offline remembered modules remain
    // in the current manifest with zero discovery entities, so their offline
    // state is intentionally retained.
    if (base_changed ||
        (!current_module && !mqtt_registry_has_addr(old_module.addr))) {
      stale += 2;
    }
  }
  return stale;
}

static void mqtt_manifest_finish_cleanup() {
  mqtt_manifest_cleanup_active = false;
  mqtt_manifest_cleanup_module = 0;
  mqtt_manifest_cleanup_entity = 0;
  mqtt_manifest_cleanup_stage = 0;
  mqtt_manifest_save_current();
}

static void mqtt_manifest_end_capture_and_reconcile() {
  mqtt_manifest_capture_active = false;
  if (!mqtt_manifest_current || !mqtt_manifest_valid(*mqtt_manifest_current)) return;

  mqtt_manifest_last_delete_count = 0;

  // Migration from v1.7.39: that release already performed the exhaustive
  // legacy cleanup. Seed the exact manifest once, then all future reconciliation
  // is differential.
  if (!mqtt_manifest_previous_valid) {
    if (mqtt_manifest_save_current()) ++mqtt_manifest_seed_total;
    mqtt_manifest_last_stale_count = 0;
    mqtt_manifest_cleanup_active = false;
    return;
  }

  mqtt_manifest_last_stale_count = mqtt_manifest_count_stale_entities();
  if (!mqtt_manifest_last_stale_count) {
    mqtt_manifest_cleanup_active = false;
    mqtt_manifest_save_current();
    return;
  }

  mqtt_manifest_cleanup_module = 0;
  mqtt_manifest_cleanup_entity = 0;
  mqtt_manifest_cleanup_stage = 0;
  mqtt_manifest_cleanup_active = true;
  ++mqtt_manifest_cleanup_cycles;
}

static String mqtt_config_url() {
  if (master_network_ready()) {
    String url = F(OFE_WEB_ORIGIN_PREFIX);
    url += master_network_ip().toString();
    url += F("/");
    return url;
  }
  String url = F(OFE_WEB_ORIGIN_PREFIX);
  url += master_hostname;
  url += F(".local/");
  return url;
}

static String mqtt_device_json() {
  String ids = master_device_id;
  String json = F("{\"ids\":[\"");
  json += ids;
  json += F("\"],\"name\":\"0x01 " MASTER_DEVICE_NAME "\",\"mf\":\"IceCube20\",\"mdl\":\"" MASTER_MCU_MODEL "\",\"sw\":\"");
  json += MASTER_FW_VERSION;
  json += F("\",\"sn\":\"");
  json += uid_hex(master_factory_uid());
  json += F("\",\"cu\":\"");
  json += mqtt_config_url();
  json += F("\"}");
  return json;
}

static String mqtt_module_device_json(const ModuleRecord& m) {
  String ids = master_device_id;
  ids += F("_mod_");
  if (m.addr < 0x10) ids += '0';
  String hxAddr = String(m.addr, HEX);
  hxAddr.toUpperCase();
  ids += hxAddr;
  String mqttName = F("0x");
  mqttName += hxAddr;
  mqttName += ' ';
  mqttName += module_display_name(m);
  String json = F("{\"ids\":[\"");
  json += ids;
  json += F("\"],\"name\":\"");
  json += json_escape(mqttName.c_str());
  json += F("\",\"mf\":\"IceCube20\",\"mdl\":\"");
  json += module_type_name_for(m);
  json += F("\",\"sw\":\"");
  json += mqtt_fw_string(m);
  if (m.uid) {
    json += F("\",\"sn\":\"");
    json += uid_hex(m.uid);
  }
  json += F("\",\"via_device\":\"");
  json += master_device_id;
  json += F("\",\"cu\":\"");
  json += mqtt_config_url();
  json += F("\"}");
  return json;
}
static const char* mqtt_txt(const char* de, const char* en) {
  return web_text(de, en);
}

static const char* mqtt_suction_name(uint8_t level) {
  switch (level) {
    case 0: return mqtt_txt("Hoch", "High");
    case 1: return mqtt_txt("Mittel", "Medium");
    case 2: return mqtt_txt("Niedrig", "Low");
    default: return mqtt_txt("Benutzer", "Custom");
  }
}

static const char* mqtt_state_text(int state) {
  switch (state) {
    case ofe_mqtt_tls::MissingCa: return mqtt_txt("TLS: CA-Zertifikat fehlt oder ist ungültig", "TLS: CA certificate missing or invalid");
    case 0: return mqtt_txt("verbunden", "connected");
    case -1: return mqtt_txt("getrennt", "disconnected");
    case -2: return mqtt_txt("Verbindung fehlgeschlagen", "connect failed");
    case -3: return mqtt_txt("Verbindung verloren", "connection lost");
    case -4: return mqtt_txt("Timeout", "timeout");
    case 1: return mqtt_txt("falsches Protokoll", "bad protocol");
    case 2: return mqtt_txt("falsche Client-ID", "bad client id");
    case 3: return mqtt_txt("Server nicht verfügbar", "server unavailable");
    case 4: return mqtt_txt("falsche Zugangsdaten", "bad credentials");
    case 5: return mqtt_txt("nicht autorisiert", "not authorized");
    default: return mqtt_txt("unbekannt", "unknown");
  }
}

static void mqtt_publish_discovery_entity(const char* component, const char* suffix, const char* name,
                                          const char* value_template, const char* unit = nullptr,
                                          const char* device_class = nullptr,
                                          const char* state_class = nullptr,
                                          bool binary = false) {
  if (!mqtt_ha_discovery || !mqtt_client.connected()) return;
  if (!developer_mode_enabled && (!strcmp(suffix, "heap") || !strcmp(suffix, "heap_min") || !strcmp(suffix, "loop_max"))) {
    if (!mqtt_publish_measured(mqtt_discovery_topic(component, master_device_id, suffix).c_str(), "", true))
      mqtt_discovery_publish_failed = true;
    return;
  }
  String object = master_device_id;
  object += "_";
  object += suffix;
  OfePsramTextBuffer& payload = mqtt_discovery_payload_buffer;
  payload.clear();
  if (master_extmem_malloc_enabled)
    payload.reservePreferred(MASTER_MQTT_DISCOVERY_PAYLOAD_RESERVE_PSRAM, 1536UL);
  else
    payload.reserveInternal(1536UL);
  payload += F("{\"name\":\"");
  payload += name;
  payload += F("\",\"uniq_id\":\"");
  payload += object;
  payload += F("\",\"stat_t\":\"");
  payload += mqtt_topic_path("state");
  if (!strncmp(suffix, "feedback_", 9) || !strcmp(suffix, "output_fault")) {
    payload += F("\",\"availability_mode\":\"all\",\"availability\":[{\"topic\":\"");
    payload += mqtt_topic_path("status");
    payload += F("\"},{\"topic\":\"");
    payload += mqtt_topic_path("state");
    payload += F("\",\"value_template\":\"{{ 'online' if value_json.get('feedback_valid', false) else 'offline' }}\"}],\"val_tpl\":\"");
  } else {
    payload += F("\",\"avty_t\":\"");
    payload += mqtt_topic_path("status");
    payload += F("\",\"pl_avail\":\"online\",\"pl_not_avail\":\"offline\",\"val_tpl\":\"");
  }
  payload += value_template;
  payload += F("\"");
  if (!strcmp(suffix, "alarm_count") || !strcmp(suffix, "alarm_text")) {
    payload += F(",\"json_attr_t\":\""); payload += mqtt_topic_path("state");
    payload += F("\",\"json_attr_tpl\":\"{{ {'alarms': value_json.get('alarms', []), 'alarm_count': value_json.get('alarm_count', 0) | int} | tojson }}\"");
  }
  if (binary) {
    payload += F(",\"pl_on\":\"ON\",\"pl_off\":\"OFF\"");
  }
  if (unit && unit[0]) {
    payload += F(",\"unit_of_meas\":\"");
    payload += unit;
    payload += F("\"");
  }
  if (device_class && device_class[0]) {
    payload += F(",\"dev_cla\":\"");
    payload += device_class;
    payload += F("\"");
  }
  if (state_class && state_class[0]) {
    payload += F(",\"stat_cla\":\"");
    payload += state_class;
    payload += F("\"");
  }
  if (!strcmp(suffix, "feedback_power")) payload += F(",\"sug_dsp_prc\":0");
  if (!strcmp(suffix, "serial_number") || !strcmp(suffix, "firmware") || !strcmp(suffix, "cpu") ||
      !strcmp(suffix, "heap") || !strcmp(suffix, "wifi_rssi") || !strcmp(suffix, "ip") ||
      !strcmp(suffix, "network_transport") || !strcmp(suffix, "datetime") || !strcmp(suffix, "mqtt_state") || !strcmp(suffix, "mqtt_state_code") ||
      !strcmp(suffix, "uptime") || !strcmp(suffix, "heap_min") || !strcmp(suffix, "loop_max"))
    payload += F(",\"ent_cat\":\"diagnostic\"");
  payload += F(",\"icon\":\""); payload += ha_entity_icon(suffix, component, unit); payload += '"';
  payload += F(",\"dev\":");
  payload += mqtt_device_json();
  payload += F("}");
  if (!mqtt_publish_measured(mqtt_discovery_topic(component, master_device_id, suffix).c_str(), payload.c_str(), true))
    mqtt_discovery_publish_failed = true;
}

static void mqtt_publish_discovery_control(const char* component, const char* suffix, const char* name,
                                           const char* value_template, const char* command_leaf,
                                           const char* extra_json) {
  if (!mqtt_ha_discovery || !mqtt_client.connected()) return;
  String object = master_device_id;
  object += "_";
  object += suffix;
  OfePsramTextBuffer& payload = mqtt_discovery_payload_buffer;
  payload.clear();
  if (master_extmem_malloc_enabled)
    payload.reservePreferred(MASTER_MQTT_DISCOVERY_PAYLOAD_RESERVE_PSRAM, 1536UL);
  else
    payload.reserveInternal(1536UL);
  payload += F("{\"name\":\"");
  payload += name;
  payload += F("\",\"uniq_id\":\"");
  payload += object;
  if (strcmp(component, "button")) {
    payload += F("\",\"stat_t\":\"");
    payload += mqtt_topic_path("state");
  }
  payload += F("\",\"cmd_t\":\"");
  payload += mqtt_topic_path(command_leaf);
  payload += F("\",\"avty_t\":\"");
  payload += mqtt_topic_path("status");
  payload += F("\",\"pl_avail\":\"online\",\"pl_not_avail\":\"offline\"");
  if (value_template && value_template[0]) {
    payload += F(",\"val_tpl\":\"");
    payload += value_template;
    payload += F("\"");
  }
  if (extra_json && extra_json[0]) payload += extra_json;
  if (!extra_json || !strstr(extra_json, "\"icon\"")) {
    payload += F(",\"icon\":\""); payload += ha_entity_icon(suffix, component); payload += '"';
  }
  payload += F(",\"dev\":");
  payload += mqtt_device_json();
  payload += F("}");
  if (!mqtt_publish_measured(mqtt_discovery_topic(component, master_device_id, suffix).c_str(), payload.c_str(), true))
    mqtt_discovery_publish_failed = true;
}


static String mqtt_module_topic(uint8_t addr, const char* leaf) {
  char path[40];
  snprintf(path, sizeof(path), "module/%02X/%s", addr, leaf ? leaf : "state");
  return mqtt_topic_path(path);
}

static void mqtt_publish_module_availability(uint8_t addr, bool online) {
  if (!mqtt_client.connected() || !mqtt_availability_cache.needsPublish(addr, online)) return;
  if (mqtt_publish_measured(mqtt_module_topic(addr, "status").c_str(), online ? "online" : "offline", true))
    mqtt_availability_cache.published(addr, online);
}

static String mqtt_module_command_leaf(uint8_t addr, const char* action) {
  char path[48];
  snprintf(path, sizeof(path), "cmd/module/%02X/%s", addr, action ? action : "set");
  return String(path);
}

static String mqtt_fw_string(const ModuleRecord& m) {
  String fw;
  fw += m.fw_major;
  fw += '.';
  fw += m.fw_minor;
  fw += '.';
  fw += m.fw_patch;
  if (m.fw_suffix[0]) fw += m.fw_suffix;
  return fw;
}

static uint8_t mqtt_sorted_module_indices(uint8_t* order, uint8_t max_count) {
  const uint8_t count = master_read_registry().count() < max_count ? master_read_registry().count() : max_count;
  for (uint8_t i = 0; i < count; ++i) order[i] = i;
  for (uint8_t i = 1; i < count; ++i) {
    const uint8_t key = order[i];
    const uint8_t key_addr = master_read_registry().at(key).addr;
    int8_t j = (int8_t)i - 1;
    while (j >= 0 && master_read_registry().at(order[j]).addr > key_addr) {
      order[j + 1] = order[j];
      --j;
    }
    order[j + 1] = key;
  }
  return count;
}
static const char* mqtt_weller_filter_text(uint8_t status) {
  if (status == 1) return mqtt_txt("sehr gut", "very good");
  if (status == 10) return mqtt_txt("bald wechseln", "change soon");
  if (status == 100) return mqtt_txt("Filter wechseln", "change filter");
  return mqtt_txt("unbekannt", "unknown");
}

static const char* mqtt_fanio_filter_mode_text(uint8_t mode) {
  switch (mode) {
    case 1: return mqtt_txt("Nur Laufzeit", "Runtime only");
    case 2: return mqtt_txt("Nur Drucksensor", "Pressure only");
    case 3: return mqtt_txt("Laufzeit + Drucksensor", "Runtime + pressure");
    default: return mqtt_txt("Aus", "Off");
  }
}

static bool mqtt_module_has_fanio_filter_telemetry(const ModuleRecord& m) {
  // Weller advertises CAP_FILTER_SENSOR for its own filter status/runtime
  // protocol, but it has no Fan/IO pressure sensor or filter-mode telemetry.
  return m.type == MODULE_FAN_IO_PRO ||
         (m.type != MODULE_WELLER_ZERO_SMOG && (m.caps & CAP_FILTER_SENSOR));
}

static uint8_t mqtt_fanio_filter_mode(const ModuleRecord& m) {
  if (!mqtt_module_has_fanio_filter_telemetry(m)) return 0;
  if (m.fanio_filter_runtime_valid && m.fanio_filter_mode <= 3) {
    return m.fanio_filter_mode;
  }

  // Older Fan/IO Pro firmware may not append the mode to telemetry. Its
  // descriptor still contains the authoritative persisted filter_mode header.
  if (m.universal_descriptor_valid) {
    const char* line = m.universal_descriptor;
    while (line && *line) {
      while (*line == ' ' || *line == '\t' || *line == '\r') ++line;
      if (!strncmp(line, "filter_mode=", 12)) {
        const unsigned long mode = strtoul(line + 12, nullptr, 10);
        return mode <= 3 ? (uint8_t)mode : 0;
      }
      line = strchr(line, '\n');
      if (line) ++line;
    }
  }
  return 0;
}

static String mqtt_io_input_label(const ModuleRecord& m, uint8_t bit) {
  const char* alias = bit == 0 ? m.io_in1_alias : (bit == 1 ? m.io_in2_alias : nullptr);
  if (alias && alias[0]) return String(alias);
  return String("IN") + String(bit + 1);
}

static bool mqtt_universal_role_matches(const MqttUniversalEntityDef& def, const char* a, const char* b = nullptr) {
  String role = def.role;
  role.toLowerCase();
  return role == a || (b && role == b);
}

static bool mqtt_universal_input_def(const MqttUniversalEntityDef& def) {
  if (!def.valid || def.id < 20) return false;
  String type = def.type;
  String mode = def.mode;
  type.toLowerCase();
  mode.toLowerCase();
  const bool readable_bool = (type == "binary_sensor" || type == "switch") && mode.indexOf('r') >= 0;
  return readable_bool && mqtt_universal_role_matches(def, "main_input", "input");
}

static bool mqtt_universal_output_def(const MqttUniversalEntityDef& def) {
  if (!def.valid || def.id < 20) return false;
  String role = def.role;
  role.toLowerCase();
  return role == "main_output_enable" || role == "main_output_power" || role == "output_enable" || role == "output_power" || role == "output";
}

static bool mqtt_module_has_descriptor(const ModuleRecord& m) {
  return (m.caps & CAP_DESCRIPTOR) && m.universal_descriptor_valid;
}

static bool mqtt_module_provides_extractor_output(const ModuleRecord& m) {
  if (!m.online) return false;
  if ((m.type == MODULE_FAN_IO || m.type == MODULE_FAN_IO_PRO) && m.universal_descriptor_valid) {
    const char* configured = strstr(m.universal_descriptor, "fan_enabled=");
    if (configured && configured[12] == '0') return false;
  }
  if (m.caps & (CAP_RELAY_OUTPUT | CAP_PWM_OUTPUT)) return true;
  if (!(m.caps & CAP_ENTITY_CONTROL) || !mqtt_module_has_descriptor(m)) return false;
  bool has_enable = false;
  bool has_power = false;
  const char* scan = m.universal_descriptor;
  while (scan && *scan) {
    const char* next = strchr(scan, '\n');
    char line[1024];
    size_t len = next ? (size_t)(next - scan) : strlen(scan);
    if (len >= sizeof(line)) len = sizeof(line) - 1;
    memcpy(line, scan, len);
    line[len] = 0;
    MqttUniversalEntityDef def;
    if (mqtt_parse_universal_descriptor_line(line, def) && mqtt_universal_output_def(def)) {
      String type = def.type;
      String role = def.role;
      type.toLowerCase();
      role.toLowerCase();
      if (type == "switch" && (role == "main_output_enable" || role == "output_enable" || role == "output")) has_enable = true;
      if (type == "number" && (role == "main_output_power" || role == "output_power")) has_power = true;
      if (has_enable || has_power) return true;
    }
    scan = next ? next + 1 : nullptr;
  }
  return false;
}

static void mqtt_append_option(String& extra, const String& option) {
  extra += '"';
  extra += json_escape(option.c_str());
  extra += '"';
}

static String mqtt_route_input_code(uint8_t source_type, uint8_t source_addr, uint8_t source_bit) {
  return String(source_type) + "," + String(source_addr) + "," + String(source_bit);
}

static bool mqtt_parse_route_input_code(const String& value, uint8_t& source_type, uint8_t& source_addr, uint8_t& source_bit) {
  String v = value;
  v.trim();
  if (!v.length()) return false;
  if (v == "0") {
    source_type = MasterScheduler::INPUT_SRC_NONE;
    source_addr = 0;
    source_bit = 0;
    return true;
  }
  int p1 = v.indexOf(':');
  int p2 = p1 >= 0 ? v.indexOf(':', p1 + 1) : -1;
  if (p1 < 0 || p2 < 0) {
    p1 = v.indexOf(',');
    p2 = p1 >= 0 ? v.indexOf(',', p1 + 1) : -1;
  }
  if (p1 < 0 || p2 < 0) return false;
  source_type = (uint8_t)strtoul(v.substring(0, p1).c_str(), nullptr, 0);
  source_addr = (uint8_t)strtoul(v.substring(p1 + 1, p2).c_str(), nullptr, 0);
  source_bit = (uint8_t)strtoul(v.substring(p2 + 1).c_str(), nullptr, 0);
  return source_type <= MasterScheduler::INPUT_SRC_UNIVERSAL_ENTITY;
}
static String mqtt_route_addr_label(uint8_t addr) {
  if (!addr) return String();
  const ModuleRecord* m = master_read_registry().find(addr);
  if (m) return module_addr_display_name(*m);
  char buf[5];
  snprintf(buf, sizeof(buf), "0x%02X", addr);
  return String(buf);
}

static String mqtt_unavailable_route_label(const char* de, const char* en, uint8_t addr) {
  String out = mqtt_txt(de, en);
  String detail = mqtt_route_addr_label(addr);
  if (detail.length()) {
    out += " (";
    out += detail;
    out += ")";
  }
  return out;
}

static bool mqtt_has_online_jbc_modules() {
  for (uint8_t i = 0; i < master_read_registry().count(); ++i) {
    const ModuleRecord& m = master_read_registry().at(i);
    if (m.online && (m.caps & CAP_JBC_ACTIVITY)) return true;
  }
  return false;
}
static String mqtt_main_input_label(uint8_t source_type, uint8_t source_addr, uint8_t source_bit) {
  if (source_type == MasterScheduler::INPUT_SRC_NONE) return mqtt_txt("Kein Eingang", "No input");
  if (source_type == MasterScheduler::INPUT_SRC_JBC_WORK) {
    if (!source_addr) return mqtt_has_online_jbc_modules() ? mqtt_txt("Alle JBC-Module", "All JBC modules") : mqtt_txt("Kein Eingang (Alle JBC-Module)", "No input (All JBC modules)");
    const ModuleRecord* m = master_read_registry().find(source_addr);
    return (m && m->online && (m->caps & CAP_JBC_ACTIVITY)) ? module_addr_display_name(*m) : mqtt_unavailable_route_label("Kein Eingang", "No input", source_addr);
  }
  if (source_type == MasterScheduler::INPUT_SRC_IO_INPUT) {
    const ModuleRecord* m = master_read_registry().find(source_addr);
    if (!m || !m->online || !(m->caps & CAP_INPUT_KEYS)) {
      String out = mqtt_unavailable_route_label("Kein Eingang", "No input", source_addr);
      if (m) { out += " - "; out += mqtt_io_input_label(*m, source_bit); }
      return out;
    }
    String out = module_addr_display_name(*m);
    out += " - ";
    out += mqtt_io_input_label(*m, source_bit);
    return out;
  }
  if (source_type == MasterScheduler::INPUT_SRC_UNIVERSAL_ENTITY) {
    const ModuleRecord* m = master_read_registry().find(source_addr);
    String suffix;
    if (m && m->universal_descriptor_valid) {
      const char* scan = m->universal_descriptor;
      while (scan && *scan) {
        const char* next = strchr(scan, '\n');
        char line[1024];
        size_t len = next ? (size_t)(next - scan) : strlen(scan);
        if (len >= sizeof(line)) len = sizeof(line) - 1;
        memcpy(line, scan, len);
        line[len] = 0;
        MqttUniversalEntityDef def;
        if (mqtt_parse_universal_descriptor_line(line, def) && def.id == source_bit) {
          suffix = def.label.length() ? def.label : def.key;
          break;
        }
        scan = next ? next + 1 : nullptr;
      }
    }
    if (!suffix.length()) suffix = String("Entity ") + String(source_bit);
    if (!m || !m->online || !mqtt_module_has_descriptor(*m)) {
      String out = mqtt_unavailable_route_label("Kein Eingang", "No input", source_addr);
      out += " - ";
      out += suffix;
      return out;
    }
    String out = module_addr_display_name(*m);
    out += " - ";
    out += suffix;
    return out;
  }
  return mqtt_txt("Kein Eingang", "No input");
}

static String mqtt_main_output_unavailable_label(uint8_t addr) {
  return mqtt_unavailable_route_label("Kein Ausgang", "No output", addr);
}

static String mqtt_main_output_label(uint8_t addr) {
  if (!addr) {
    String out = String("Auto");
    const uint8_t effective = master_read_scheduler().autoOutputCandidateAddr();
    if (effective) {
      out += " (";
      out += mqtt_route_addr_label(effective);
      out += ")";
    } else {
      out += " (";
      out += mqtt_main_output_unavailable_label();
      out += ")";
    }
    return out;
  }
  const ModuleRecord* m = master_read_registry().find(addr);
  return (m && m->online && mqtt_module_provides_extractor_output(*m)) ? module_addr_display_name(*m) : mqtt_main_output_unavailable_label(addr);
}

static String mqtt_main_input_options_extra() {
  String extra = F(",\"options\":[");
  bool first = true;
  auto add = [&](const String& option) {
    if (!first) extra += ',';
    first = false;
    mqtt_append_option(extra, option);
  };
  add(mqtt_main_input_label(MasterScheduler::INPUT_SRC_NONE, 0, 0));
  if (mqtt_has_online_jbc_modules()) add(mqtt_main_input_label(MasterScheduler::INPUT_SRC_JBC_WORK, 0, 0));
  uint8_t order[ModuleRegistry::MAX_MODULES];
  const uint8_t count = mqtt_sorted_module_indices(order, sizeof(order));
  for (uint8_t oi = 0; oi < count; ++oi) {
    const ModuleRecord& m = master_read_registry().at(order[oi]);
    if (!m.online) continue;
    if (m.caps & CAP_JBC_ACTIVITY) add(mqtt_main_input_label(MasterScheduler::INPUT_SRC_JBC_WORK, m.addr, 0));
    if ((m.caps & CAP_INPUT_KEYS) && !mqtt_module_has_descriptor(m)) {
      add(mqtt_main_input_label(MasterScheduler::INPUT_SRC_IO_INPUT, m.addr, 0));
      add(mqtt_main_input_label(MasterScheduler::INPUT_SRC_IO_INPUT, m.addr, 1));
    }
    if (mqtt_module_has_descriptor(m)) {
      const char* scan = m.universal_descriptor;
      while (scan && *scan) {
        const char* next = strchr(scan, '\n');
        char line[1024];
        size_t len = next ? (size_t)(next - scan) : strlen(scan);
        if (len >= sizeof(line)) len = sizeof(line) - 1;
        memcpy(line, scan, len);
        line[len] = 0;
        MqttUniversalEntityDef def;
        if (mqtt_parse_universal_descriptor_line(line, def) && mqtt_universal_input_def(def)) add(mqtt_main_input_label(MasterScheduler::INPUT_SRC_UNIVERSAL_ENTITY, m.addr, def.id));
        scan = next ? next + 1 : nullptr;
      }
    }
  }
  const String current = mqtt_main_input_label(
    master_read_scheduler().mainInputSourceType(),
    master_read_scheduler().mainInputSourceAddr(),
    master_read_scheduler().mainInputSourceBit());
  bool current_present = false;
  if (current.length()) {
    String scan_options = extra;
    for (int pos = 0; pos >= 0 && !current_present;) {
      pos = scan_options.indexOf('\"', pos);
      if (pos < 0) break;
      int end = scan_options.indexOf('\"', pos + 1);
      if (end < 0) break;
      if (scan_options.substring(pos + 1, end) == current) current_present = true;
      pos = end + 1;
    }
    if (!current_present) add(current);
  }
  extra += F("],\"icon\":\"mdi:source-branch\"");
  return extra;
}

static String mqtt_main_output_options_extra() {
  String extra = F(",\"options\":[");
  bool first = true;
  auto add = [&](const String& option) {
    if (!first) extra += ',';
    first = false;
    mqtt_append_option(extra, option);
  };
  add(mqtt_main_output_label(0));
  const uint8_t preferred = master_read_scheduler().preferredOutputAddr();
  if (preferred) {
    const ModuleRecord* pm = master_read_registry().find(preferred);
    if (!pm || !pm->online || !mqtt_module_provides_extractor_output(*pm)) add(mqtt_main_output_unavailable_label(master_read_scheduler().preferredOutputAddr()));
  }
  uint8_t order[ModuleRegistry::MAX_MODULES];
  const uint8_t count = mqtt_sorted_module_indices(order, sizeof(order));
  for (uint8_t oi = 0; oi < count; ++oi) {
    const ModuleRecord& m = master_read_registry().at(order[oi]);
    if (m.online && mqtt_module_provides_extractor_output(m)) add(mqtt_main_output_label(m.addr));
  }
  extra += F("],\"icon\":\"mdi:fan\"");
  return extra;
}

static void ha_append_route_options_uncached(OfePsramTextBuffer& json) {
  // Reuse MQTT's labels/options, including remembered offline selections.
  json += ",\"ha_routes\":{\"main_input\":{\"value\":\"";
  json += json_escape(mqtt_main_input_label(master_read_scheduler().mainInputSourceType(), master_read_scheduler().mainInputSourceAddr(), master_read_scheduler().mainInputSourceBit()).c_str());
  json += '"';
  json += mqtt_main_input_options_extra();
  json += "},\"main_output\":{\"value\":\"";
  json += json_escape(mqtt_main_output_label(master_read_scheduler().preferredOutputAddr()).c_str());
  json += '"';
  json += mqtt_main_output_options_extra();
  json += "}}";
}

static void ha_route_metadata_key(HaMetadataKey& key) {
  key.text(web_lang);
  key.scalar(master_read_scheduler().mainInputSourceType());
  key.scalar(master_read_scheduler().mainInputSourceAddr());
  key.scalar(master_read_scheduler().mainInputSourceBit());
  key.scalar(master_read_scheduler().preferredOutputAddr());
  key.scalar(master_read_registry().count());
  // Registry order also determines the automatic output candidate. All of its
  // dependencies are metadata below; no GPIO values or telemetry in the key.
  for (uint8_t i = 0; i < master_read_registry().count(); ++i) {
    const ModuleRecord& m = master_read_registry().at(i);
    key.scalar(m.uid);
    key.scalar(m.addr);
    key.scalar(m.type);
    key.scalar(m.caps);
    key.scalar(m.online);
    key.text(m.label);
    key.text(m.io_in1_alias);
    key.text(m.io_in2_alias);
    key.scalar(m.universal_descriptor_valid);
    key.text(m.universal_descriptor_valid ? m.universal_descriptor : "");
  }
}

static void ha_append_route_options(OfePsramTextBuffer& json) {
  static HaMetadataCache cache;
  cache.appendTo(json, ha_route_metadata_key, ha_append_route_options_uncached);
}

static String mqtt_route_options_signature_now() {
  String sig;
  sig.reserve(192);
  sig += web_lang;
  sig += '|';
  sig += master_read_scheduler().activeOutputMinSelectFlow();
  sig += ':';
  sig += master_read_scheduler().activeOutputMaxSelectFlow();
  sig += '|';
  sig += mqtt_main_input_options_extra();
  sig += '|';
  sig += mqtt_main_output_options_extra();
  return sig;
}

static void mqtt_mark_discovery_dirty() {
  mqtt_discovery_published = false;
  mqtt_next_discovery_check_ms = 0;
}

static bool mqtt_find_main_input_by_label(const String& value, uint8_t& source_type, uint8_t& source_addr, uint8_t& source_bit) {
  if (mqtt_parse_route_input_code(value, source_type, source_addr, source_bit)) return true;
  if (value == mqtt_main_input_label(MasterScheduler::INPUT_SRC_NONE, 0, 0)) { source_type = MasterScheduler::INPUT_SRC_NONE; source_addr = 0; source_bit = 0; return true; }
  if (mqtt_has_online_jbc_modules() && value == mqtt_main_input_label(MasterScheduler::INPUT_SRC_JBC_WORK, 0, 0)) { source_type = MasterScheduler::INPUT_SRC_JBC_WORK; source_addr = 0; source_bit = 0; return true; }
  for (uint8_t i = 0; i < master_read_registry().count(); ++i) {
    const ModuleRecord& m = master_read_registry().at(i);
    if (!m.online) continue;
    if ((m.caps & CAP_JBC_ACTIVITY) && value == mqtt_main_input_label(MasterScheduler::INPUT_SRC_JBC_WORK, m.addr, 0)) { source_type = MasterScheduler::INPUT_SRC_JBC_WORK; source_addr = m.addr; source_bit = 0; return true; }
    if ((m.caps & CAP_INPUT_KEYS) && !mqtt_module_has_descriptor(m)) {
      for (uint8_t bit = 0; bit < 2; ++bit) if (value == mqtt_main_input_label(MasterScheduler::INPUT_SRC_IO_INPUT, m.addr, bit)) { source_type = MasterScheduler::INPUT_SRC_IO_INPUT; source_addr = m.addr; source_bit = bit; return true; }
    }
    if (mqtt_module_has_descriptor(m)) {
      const char* scan = m.universal_descriptor;
      while (scan && *scan) {
        const char* next = strchr(scan, '\n');
        char line[1024];
        size_t len = next ? (size_t)(next - scan) : strlen(scan);
        if (len >= sizeof(line)) len = sizeof(line) - 1;
        memcpy(line, scan, len);
        line[len] = 0;
        MqttUniversalEntityDef def;
        if (mqtt_parse_universal_descriptor_line(line, def) && mqtt_universal_input_def(def) && value == mqtt_main_input_label(MasterScheduler::INPUT_SRC_UNIVERSAL_ENTITY, m.addr, def.id)) { source_type = MasterScheduler::INPUT_SRC_UNIVERSAL_ENTITY; source_addr = m.addr; source_bit = def.id; return true; }
        scan = next ? next + 1 : nullptr;
      }
    }
  }
  return false;
}

static bool mqtt_find_main_output_by_label(const String& value, uint8_t& addr) {
  if (value == mqtt_main_output_label(0) || value == mqtt_main_output_unavailable_label() || value == "0" || value == "Auto" || value.startsWith("Auto (")) { addr = 0; return true; }
  if (value.startsWith("0x") || value.startsWith("0X")) {
    addr = (uint8_t)strtoul(value.c_str(), nullptr, 0);
    return addr == 0 || (addr >= 0x10 && addr <= 0x6F);
  }
  for (uint8_t i = 0; i < master_read_registry().count(); ++i) {
    const ModuleRecord& m = master_read_registry().at(i);
    if (m.online && mqtt_module_provides_extractor_output(m) && value == mqtt_main_output_label(m.addr)) { addr = m.addr; return true; }
  }
  return false;
}


static bool mqtt_ascii_ci_eq(const String& a, const char* b) {
  return a.equalsIgnoreCase(String(b));
}


static String mqtt_descriptor_meta(const char* line, const char* key) {
  return entity_span_string(ofe_entity::metadata(ofe_entity::text(line), key));
}

static bool mqtt_parse_universal_descriptor_line(const char* line, MqttUniversalEntityDef& out) {
  out = MqttUniversalEntityDef();
  ofe_entity::Definition def;
  if (!ofe_entity::parse(ofe_entity::text(line), def) || def.id < 20) return false;
  out.valid = true;
  out.id = def.id;
  out.type = entity_span_string(def.type); out.type.toLowerCase();
  out.key = entity_span_string(def.key);
  out.mode = entity_span_string(ofe_entity::access(def));
  out.label = entity_span_string(ofe_entity::label(def, strcmp(web_lang, "de") == 0));
  out.unit = mqtt_descriptor_meta(line, "unit");
  out.min_value = mqtt_descriptor_meta(line, "min");
  out.max_value = mqtt_descriptor_meta(line, "max");
  out.step = mqtt_descriptor_meta(line, "step");
  out.options = mqtt_descriptor_meta(line, "options");
  out.values = mqtt_descriptor_meta(line, "values");
  out.role = mqtt_descriptor_meta(line, "role");
  out.access = out.mode;
  out.time_base = mqtt_descriptor_meta(line, "time_base");
  if (!out.time_base.length()) out.time_base = mqtt_descriptor_meta(line, "tb");
  out.time_display = mqtt_descriptor_meta(line, "time_display");
  if (!out.time_display.length()) out.time_display = mqtt_descriptor_meta(line, "tf");
  out.time_base.toLowerCase(); out.time_display.toLowerCase();
  return true;
}

static String mqtt_universal_entity_access(const MqttUniversalEntityDef& def) {
  String mode = def.access.length() ? def.access : def.mode;
  mode.trim();
  mode.toLowerCase();
  if (mode != "ro" && mode != "rw" && mode != "wo") mode = def.mode;
  mode.trim();
  mode.toLowerCase();
  return mode;
}

static bool mqtt_universal_entity_readable(const MqttUniversalEntityDef& def) {
  const String mode = mqtt_universal_entity_access(def);
  return mode == "ro" || mode == "rw";
}

static bool mqtt_universal_entity_writable(const MqttUniversalEntityDef& def) {
  const String mode = mqtt_universal_entity_access(def);
  return mode == "wo" || mode == "rw";
}

static String mqtt_universal_entity_value(const UniversalEntityState& e, ofe_entity::Encoding encoding = ofe_entity::Encoding::Auto) {
  char raw[sizeof(e.data) + 1];
  ofe_entity::rawText(e.data, e.len <= sizeof(e.data) ? e.len : sizeof(e.data), raw, sizeof(raw), encoding);
  return String(raw);
}

static bool mqtt_universal_descriptor_def_for_entity(const ModuleRecord& m, uint8_t entity_id, MqttUniversalEntityDef& out) {
  if (!mqtt_module_has_descriptor(m)) return false;
  const char* p = m.universal_descriptor;
  while (p && *p) {
    const char* next = strchr(p, '\n');
    char line[1024];
    size_t len = next ? (size_t)(next - p) : strlen(p);
    if (len >= sizeof(line)) len = sizeof(line) - 1;
    memcpy(line, p, len);
    line[len] = 0;
    if (mqtt_parse_universal_descriptor_line(line, out) && out.id == entity_id) return true;
    p = next ? next + 1 : nullptr;
  }
  return false;
}

static String mqtt_universal_list_token(const String& list, uint8_t index) {
  return entity_span_string(ofe_entity::listItem(ofe_entity::text(list.c_str()), index));
}

static String mqtt_universal_select_command_value(const MqttUniversalEntityDef& def, const String& selected) {
  if (!def.options.length() || !def.values.length()) return selected;
  for (uint8_t i = 0; i < 32; ++i) {
    String label = mqtt_universal_list_token(def.options, i);
    String value = mqtt_universal_list_token(def.values, i);
    if (!label.length() && !value.length()) break;
    if (!value.length()) value = label;
    if (selected == label || selected == value) return value;
  }
  return selected;
}

static String mqtt_universal_entity_value_with_def(const UniversalEntityState& e, const ofe_entity::Definition& def) {
  const String raw = mqtt_universal_entity_value(e, ofe_entity::valueEncoding(def));
  if (ofe_entity::equal(def.type, "number") &&
      (ofe_entity::equal(ofe_entity::access(def), "rw") || ofe_entity::equal(ofe_entity::access(def), "wo"))) return raw;
  return entity_display_string(def, raw.c_str());
}

static String mqtt_universal_entity_value_for_def(const ModuleRecord& m, const UniversalEntityState& e) {
  ofe_entity::Definition def;
  if (m.universal_descriptor_valid && ofe_entity::find(m.universal_descriptor, e.id, def))
    return mqtt_universal_entity_value_with_def(e, def);
  return mqtt_universal_entity_value(e);
}

static const UniversalEntityState* mqtt_universal_state_by_id(const ModuleRecord& m, uint8_t id) {
  for (uint8_t i = 0; i < m.universal_entity_count && i < ModuleRecord::UNIVERSAL_ENTITY_MAX; ++i) {
    if (m.universal_entities[i].id == id) return &m.universal_entities[i];
  }
  return nullptr;
}

static String mqtt_universal_entity_extra(const MqttUniversalEntityDef& def, const char* component) {
  String extra;
  if (!strcmp(component, "switch") || !strcmp(component, "binary_sensor")) {
    if (!strcmp(component, "switch")) extra += F(",\"pl_on\":\"ON\",\"pl_off\":\"OFF\",\"stat_on\":\"ON\",\"stat_off\":\"OFF\"");
    return extra;
  }
  if (!strcmp(component, "number")) {
    extra += F(",\"min\":"); extra += def.min_value.length() ? def.min_value : String(0);
    extra += F(",\"max\":"); extra += def.max_value.length() ? def.max_value : String(100);
    extra += F(",\"step\":"); extra += def.step.length() ? def.step : String(1);
    extra += F(",\"mode\":\"slider\"");
  }
  if (!strcmp(component, "select") && def.options.length()) {
    extra += F(",\"options\":[");
    String opts = def.options;
    opts.replace(";", "|");
    uint16_t pos = 0;
    bool first = true;
    while (pos <= opts.length()) {
      int next = opts.indexOf('|', pos);
      String item = next >= 0 ? opts.substring(pos, next) : opts.substring(pos);
      item.trim();
      if (item.length()) { if (!first) extra += ','; first = false; extra += '"'; extra += json_escape(item.c_str()); extra += '"'; }
      if (next < 0) break;
      pos = (uint16_t)(next + 1);
    }
    extra += ']';
  }
  // d/h/m is emitted as human-readable text (e.g. "6d 16h 5m"), so a raw
  // unit such as "min" would make Home Assistant display a misleading suffix.
  const bool duration_text = strcmp(component, "number") && mqtt_ascii_ci_eq(def.time_display, "dhm") && def.time_base.length() && !mqtt_ascii_ci_eq(def.time_base, "none");
  if (def.unit.length() && !duration_text) { extra += F(",\"unit_of_meas\":\""); extra += json_escape(def.unit.c_str()); extra += '"'; }
  return extra;
}

static void mqtt_clear_module_entity(uint8_t addr, const char* component, const char* suffix);

static void mqtt_publish_universal_descriptor_entities(const ModuleRecord& m, const String& base) {
  if (!mqtt_module_has_descriptor(m)) return;
  bool seen_entity_id[256] = {false};
  const char* p = m.universal_descriptor;
  while (p && *p) {
    const char* next = strchr(p, '\n');
    char line[1024];
    size_t len = next ? (size_t)(next - p) : strlen(p);
    if (len >= sizeof(line)) len = sizeof(line) - 1;
    memcpy(line, p, len);
    line[len] = 0;
    MqttUniversalEntityDef def;
    if (mqtt_parse_universal_descriptor_line(line, def)) {
      if (seen_entity_id[def.id]) { p = next ? next + 1 : nullptr; continue; }
      seen_entity_id[def.id] = true;
      // Fan/IO Pro filter values have dedicated MQTT entities with stable names
      // and direct telemetry. Avoid duplicate generic entity_63/64/66/67 entries.
      if (mqtt_module_has_fanio_filter_telemetry(m) &&
          (def.id == 63 || def.id == 64 || def.id == 66 || def.id == 67)) {
        p = next ? next + 1 : nullptr;
        continue;
      }
      const bool readable = mqtt_universal_entity_readable(def);
      const bool writable = mqtt_universal_entity_writable(def);
      const bool is_switch = mqtt_ascii_ci_eq(def.type, "switch");
      const bool is_binary = mqtt_ascii_ci_eq(def.type, "binary_sensor");
      const bool is_number = mqtt_ascii_ci_eq(def.type, "number");
      const bool is_select = mqtt_ascii_ci_eq(def.type, "select");
      const bool is_button = mqtt_ascii_ci_eq(def.type, "button");
      const bool is_sensor = mqtt_ascii_ci_eq(def.type, "sensor");
      const bool is_text = mqtt_ascii_ci_eq(def.type, "text");
      const char* component = "sensor";
      if (is_switch) component = writable ? "switch" : "binary_sensor";
      else if (is_binary) component = "binary_sensor";
      else if (is_number) component = writable ? "number" : "sensor";
      else if (is_select) component = (writable && def.options.length()) ? "select" : "sensor";
      else if (is_button && writable) component = "button";
      else if (is_text && writable) component = "text";
      else if (is_sensor) component = "sensor";
      char suffix[16];
      snprintf(suffix, sizeof(suffix), "entity_%u", def.id);
      String name = base + " " + (def.label.length() ? def.label : def.key);
      String tpl;
      if (!strcmp(component, "switch") || !strcmp(component, "binary_sensor")) tpl = "{{ 'ON' if value_json.entity_" + String(def.id) + " in ['1','ON','on','true','100'] or value_json.entity_" + String(def.id) + " == 1 else 'OFF' }}";
      else tpl = "{{ value_json.entity_" + String(def.id) + " }}";
      String extra = mqtt_universal_entity_extra(def, component);
      if (!strcmp(component, "text")) extra += F(",\"min\":0,\"max\":188,\"mode\":\"text\"");
      String icon = mqtt_descriptor_meta(line, "icon");
      if (!icon.startsWith("mdi:") && mqtt_universal_role_matches(def, "main_output_enable", "main_output_power")) icon = "mdi:fan";
      if (!icon.startsWith("mdi:")) {
        const bool time_text = strcmp(component, "number") && mqtt_ascii_ci_eq(def.time_display, "dhm") && def.time_base.length() && !mqtt_ascii_ci_eq(def.time_base, "none");
        icon = time_text ? "mdi:timer-outline" : ha_entity_icon(def.key.c_str(), component, def.unit.c_str());
      }
      if (icon.startsWith("mdi:")) { extra += ",\"icon\":\""; extra += json_escape(icon.c_str()); extra += '"'; }
      if (!strcmp(component, "sensor") && (is_sensor || is_number) && def.unit.length() &&
          (!def.time_display.length() || mqtt_ascii_ci_eq(def.time_display, "none"))) {
        if (def.unit == "KiB") extra += F(",\"dev_cla\":\"data_size\"");
        else if (def.unit == "dBm") extra += F(",\"dev_cla\":\"signal_strength\"");
        else if (def.unit == "°C") extra += F(",\"dev_cla\":\"temperature\"");
        extra += F(",\"stat_cla\":\"measurement\"");
      }
      String cmd;
      if (writable && strcmp(component, "sensor") && strcmp(component, "binary_sensor")) cmd = mqtt_module_command_leaf(m.addr, suffix);
      // WO switches still need a normal Home Assistant toggle. Publish the
      // master's command shadow as state, but never present it as device
      // readback. With a state_topic HA does not mark the switch as assumed
      // state (lightning / crossed-lightning buttons). Other WO entity types
      // remain command-only.
      const bool wo_switch_shadow = is_switch && writable && !readable;
      // If a profile edit changes the Home Assistant component for this stable
      // entity id, the persisted discovery manifest deletes exactly the old
      // component after the new desired set has been captured.
      const bool stateful = (readable || wo_switch_shadow) && strcmp(component, "button") != 0;
      mqtt_publish_module_entity(m, component, suffix, name, tpl.c_str(), extra.c_str(), cmd, stateful);
      if (is_switch && writable && !readable) {
        // Older experimental WO-switch discovery used button-style controls.
        // Remove those retained topics so HA converges to exactly one shadow-state switch.
        mqtt_clear_module_entity(m.addr, "button", suffix);
        char legacy_on[24];
        char legacy_off[24];
        snprintf(legacy_on, sizeof(legacy_on), "entity_%u_on", def.id);
        snprintf(legacy_off, sizeof(legacy_off), "entity_%u_off", def.id);
        mqtt_clear_module_entity(m.addr, "button", legacy_on);
        mqtt_clear_module_entity(m.addr, "button", legacy_off);
      }
    }
    p = next ? next + 1 : nullptr;
  }
}

static String mqtt_alias_or(const char* alias, const char* fallback) {
  return (alias && alias[0]) ? String(alias) : String(fallback);
}

static uint16_t mqtt_universal_descriptor_entity_fingerprint(const ModuleRecord& m) {
  if (!mqtt_module_has_descriptor(m)) return 0;
  uint16_t fp = 0x4F45U;
  const char* p = m.universal_descriptor;
  while (p && *p) {
    const char* next = strchr(p, '\n');
    char line[1024];
    size_t len = next ? (size_t)(next - p) : strlen(p);
    if (len >= sizeof(line)) len = sizeof(line) - 1;
    memcpy(line, p, len);
    line[len] = 0;
    MqttUniversalEntityDef def;
    if (mqtt_parse_universal_descriptor_line(line, def)) {
      fp = (uint16_t)((fp << 5) | (fp >> 11));
      fp ^= ((uint16_t)def.id << 8) ^ (uint16_t)def.type.length() ^ ((uint16_t)def.mode.length() << 3);
      fp ^= (uint16_t)def.key.length() << 1;
      fp ^= (uint16_t)def.label.length() << 4;
      fp ^= (uint16_t)def.unit.length() << 7;
      fp ^= (uint16_t)def.time_base.length() << 10;
      fp ^= (uint16_t)def.time_display.length() << 13;
    }
    p = next ? next + 1 : nullptr;
  }
  return fp;
}

static uint8_t mqtt_universal_descriptor_entity_count(const ModuleRecord& m) {
  if (!mqtt_module_has_descriptor(m)) return 0;
  uint8_t count = 0;
  bool seen_entity_id[256] = {false};
  const char* p = m.universal_descriptor;
  while (p && *p) {
    const char* next = strchr(p, '\n');
    char line[1024];
    size_t len = next ? (size_t)(next - p) : strlen(p);
    if (len >= sizeof(line)) len = sizeof(line) - 1;
    memcpy(line, p, len);
    line[len] = 0;
    MqttUniversalEntityDef def;
    if (mqtt_parse_universal_descriptor_line(line, def) && !seen_entity_id[def.id]) {
      seen_entity_id[def.id] = true;
      if (count < 255) ++count;
    }
    p = next ? next + 1 : nullptr;
  }
  return count;
}

static String mqtt_module_discovery_signature_now() {
  String sig;
  sig.reserve(160);
  sig += F("schema:mqtt_short_entity_names_v3|weller_filter_off_v1|backlight_select_v2|module_controls_v2|");
  sig += F("developer:"); sig += developer_mode_enabled ? '1' : '0';
  sig += F("lang:");
  sig += web_lang;
  sig += F("|flowmin:");
  sig += master_read_scheduler().activeOutputMinSelectFlow();
  sig += F("|flowmax:");
  sig += master_read_scheduler().activeOutputMaxSelectFlow();
  sig += '|';
  uint8_t order[ModuleRegistry::MAX_MODULES];
  const uint8_t count = mqtt_sorted_module_indices(order, sizeof(order));
  for (uint8_t oi = 0; oi < count; ++oi) {
    const ModuleRecord& m = master_read_registry().at(order[oi]);
    sig += m.addr;
    sig += ':';
    sig += m.type;
    sig += ':';
    sig += m.uid ? uid_hex(m.uid) : String("0");
    sig += ':';
    sig += m.online ? '1' : '0';
    sig += ':';
    sig += m.label[0] ? m.label : m.name;
    sig += ':';
    sig += mqtt_fw_string(m);
    sig += ':'; sig += (m.caps & CAP_MODULE_LOCATE) ? '1' : '0';
    sig += ':'; sig += ofe_module_alarm::supportsConnectionWarning(m) ? '1' : '0';
    if (m.type == MODULE_DISPLAY) { sig += ':'; sig += m.display_backlight_supported ? '1' : '0'; sig += m.display_rotation_supported ? '1' : '0'; }
    if (m.caps & (CAP_RELAY_OUTPUT | CAP_PWM_OUTPUT | CAP_DIGITAL_OUTPUT | CAP_INPUT_KEYS)) {
      sig += ':'; sig += m.io_main_alias;
      sig += ':'; sig += m.io_in1_alias;
      sig += ':'; sig += m.io_in2_alias;
      sig += ':'; sig += m.io_out1_alias;
      sig += ':'; sig += m.io_out2_alias;
    }
    if (m.type == MODULE_JBC_USB || (m.caps & CAP_JBC_USB)) {
      const JbcUsbCoreState core = jbc_usb_core_state(m);
      sig += ':'; sig += core.linked ? '1' : '0';
      sig += ':'; sig += m.jbc_usb_model;
      sig += ':'; sig += core.family;
      sig += ':'; sig += core.port_count;
      uint32_t counter_layout = 2166136261UL;
      for (uint8_t port = 0; port < core.port_count && port < 4; ++port) {
        for (size_t index = 0; index < HA_JBC_COUNTER_COUNT; ++index) {
          counter_layout ^= ha_jbc_counter_supported(m.jbc_usb_ports[port], core.family, HA_JBC_COUNTERS[index]) ? 1U : 0U;
          counter_layout *= 16777619UL;
        }
      }
      sig += ':'; sig += counter_layout;
      for (uint8_t id = 0; id < HA_JBC_CONTROL_COUNT; ++id) {
        HaJbcControl control;
        if (ha_jbc_control(m, id, false, control)) {
          sig += ':'; sig += id; sig += ':'; sig += control.minimum; sig += ':'; sig += control.maximum;
        }
      }
    }
    if (mqtt_module_has_fanio_filter_telemetry(m)) {
      sig += F(":filter_mode:");
      sig += mqtt_fanio_filter_mode(m);
    }
    if (mqtt_module_has_descriptor(m)) {
      sig += ':';
      sig += m.universal_descriptor_crc;
      sig += ':';
      sig += mqtt_universal_descriptor_entity_count(m);
      sig += ':';
      sig += mqtt_universal_descriptor_entity_fingerprint(m);
      sig += ':';
      sig += m.universal_entity_count;
    }
    sig += '|';
  }
  return sig;
}

static void mqtt_publish_discovery_custom(const char* component, const char* suffix, const char* name,
                                          const String& state_topic, const char* value_template,
                                          const String& command_topic, const char* extra_json) {
  if (!mqtt_ha_discovery || !mqtt_client.connected()) return;
  String object = master_device_id;
  object += "_";
  object += suffix;
  OfePsramTextBuffer& payload = mqtt_discovery_payload_buffer;
  payload.clear();
  if (master_extmem_malloc_enabled)
    payload.reservePreferred(MASTER_MQTT_DISCOVERY_PAYLOAD_RESERVE_PSRAM, 1536UL);
  else
    payload.reserveInternal(1536UL);
  payload += F("{\"name\":\"");
  payload += json_escape(name);
  payload += F("\",\"uniq_id\":\"");
  payload += object;
  payload += F("\",\"stat_t\":\"");
  payload += state_topic;
  if (command_topic.length()) {
    payload += F("\",\"cmd_t\":\"");
    payload += command_topic;
  }
  payload += F("\",\"avty_t\":\"");
  payload += mqtt_topic_path("status");
  payload += F("\",\"pl_avail\":\"online\",\"pl_not_avail\":\"offline\",\"val_tpl\":\"");
  payload += value_template;
  payload += F("\"");
  if (extra_json && extra_json[0]) payload += extra_json;
  payload += F(",\"dev\":");
  payload += mqtt_device_json();
  payload += F("}");
  mqtt_publish_measured(mqtt_discovery_topic(component, master_device_id, suffix).c_str(), payload.c_str(), true);
}

static String mqtt_module_availability_condition(const ModuleRecord& m, const char* suffix, bool stateful) {
  String condition;
  if (!strcmp(suffix, "cpu") || !strcmp(suffix, "heap") || !strcmp(suffix, "heap_min") ||
      !strcmp(suffix, "uptime") || !strcmp(suffix, "loop_max") || m.type == MODULE_DISPLAY) {
    if (strcmp(suffix, "online") && strcmp(suffix, "firmware") && strcmp(suffix, "serial_number") &&
        strcmp(suffix, "transport") && strcmp(suffix, "eco") && strcmp(suffix, "reboot") &&
        strcmp(suffix, "locate") && strcmp(suffix, "connection_warnings"))
      condition = "value_json.get('telemetry_valid', false)";
  }
  if (m.type == MODULE_WELLER_ZERO_SMOG && strcmp(suffix, "weller_link") &&
      (!strcmp(suffix, "speed") || !strcmp(suffix, "fan") || !strcmp(suffix, "light") || !strcmp(suffix, "reset_filter"))) {
    condition = "value_json.get('weller_link', false)";
  }
  if (!strcmp(suffix, "fault") || !strcmp(suffix, "power") || !strcmp(suffix, "relay_fan") ||
      (!strcmp(suffix, "rpm") && m.type != MODULE_WELLER_ZERO_SMOG))
    condition = "value_json.get('output_status_valid', false)";
  if (!strncmp(suffix, "entity_", 7) && stateful) {
    condition = "value_json.get('universal_entities_valid', false) and value_json.get('";
    condition += suffix; condition += "') is not none and value_json.get('";
    condition += suffix; condition += "') != ''";
  }
  if (m.type == MODULE_JBC_USB && strncmp(suffix, "jbc_", 4) == 0 && strcmp(suffix, "jbc_link")) {
    condition = "value_json.get('jbc_valid', false) and value_json.get('jbc_link', false)";
    String field = suffix;
    if (!strcmp(suffix, "jbc_station_error")) field += "_text";
    else if (!strcmp(suffix, "jbc_door")) field = "jbc_door_open";
    else if (!strcmp(suffix, "jbc_selected_power")) field += "_permille";
    else if (!strcmp(suffix, "jbc_time_to_stop")) field += "_ds";
    else if (!strcmp(suffix, "jbc_speed")) field += "_tenth_mm_s";
    else if (!strcmp(suffix, "jbc_length")) field += "_tenth_mm";
    if (!strncmp(suffix, "jbc_p", 5) && suffix[5] >= '1' && suffix[5] <= '4' && suffix[6] == '_') {
      condition += " and value_json.get('";
      condition += String(suffix).substring(0, 7); condition += "valid', false)";
      if (field.endsWith("_tool")) field += "_name";
      else if (field.endsWith("_error")) field += "_text";
    }
    condition += " and value_json.get('"; condition += field; condition += "') is not none";
    condition += " and value_json.get('"; condition += field; condition += "') != '-'";
    condition += " and (value_json.get('"; condition += field; condition += "') is not number or value_json.get('";
    condition += field; condition += "') >= 0)";
    if (!strcmp(suffix, "jbc_station_name")) condition += " and value_json.get('jbc_station_name') != ''";
  }
  return condition;
}

static void mqtt_publish_module_entity(const ModuleRecord& m, const char* component, const char* suffix, const String& name,
                                       const char* value_template, const char* extra_json = nullptr,
                                       const String& command_leaf = String(), bool stateful = true) {
  if (!developer_mode_enabled && (!strcmp(suffix, "heap") || !strcmp(suffix, "heap_min") || !strcmp(suffix, "loop_max"))) return;
  char full_suffix[96];
  snprintf(full_suffix, sizeof(full_suffix), "mod_%02X_%s", m.addr, suffix);
  String object = master_device_id;
  object += "_";
  object += full_suffix;
  String cmd_topic;
  if (command_leaf.length()) cmd_topic = mqtt_topic_path(command_leaf.c_str());
  OfePsramTextBuffer& payload = mqtt_discovery_payload_buffer;
  payload.clear();
  if (master_extmem_malloc_enabled)
    payload.reservePreferred(MASTER_MQTT_DISCOVERY_PAYLOAD_RESERVE_PSRAM, 1536UL);
  else
    payload.reserveInternal(1536UL);
  payload += F("{\"name\":\"");
  String entity_name = name;
  entity_name.trim();
  payload += json_escape(entity_name.c_str());
  payload += F("\",\"uniq_id\":\"");
  payload += object;
  payload += F("\"");
  if (stateful) {
    payload += F(",\"stat_t\":\"");
    payload += mqtt_module_topic(m.addr, "state");
    payload += F("\"");
  }
  if (cmd_topic.length()) {
    payload += F(",\"cmd_t\":\"");
    payload += cmd_topic;
    payload += F("\"");
  }
  const String condition = mqtt_module_availability_condition(m, suffix, stateful);
  if (condition.length()) {
    payload += F(",\"availability_mode\":\"all\",\"availability\":[{\"topic\":\"");
    payload += mqtt_module_topic(m.addr, "status");
    payload += F("\"},{\"topic\":\"");
    payload += mqtt_module_topic(m.addr, "state");
    payload += F("\",\"value_template\":\"{{ 'online' if ");
    payload += condition;
    payload += F(" else 'offline' }}\"}]");
  } else {
    payload += F(",\"avty_t\":\"");
    payload += !strcmp(suffix, "online") ? mqtt_topic_path("status") : mqtt_module_topic(m.addr, "status");
    payload += F("\",\"pl_avail\":\"online\",\"pl_not_avail\":\"offline\"");
  }
  if (stateful && value_template && value_template[0]) {
    payload += F(",\"val_tpl\":\"");
    payload += value_template;
    payload += F("\"");
  }
  if (extra_json && extra_json[0]) payload += extra_json;
  if ((!strcmp(suffix, "online") || !strcmp(suffix, "firmware") || !strcmp(suffix, "cpu") ||
       !strcmp(suffix, "heap") || !strcmp(suffix, "uptime") || !strcmp(suffix, "heap_min") ||
       !strcmp(suffix, "loop_max") || !strcmp(suffix, "transport") || !strcmp(suffix, "reboot") ||
       !strcmp(suffix, "locate") || !strcmp(suffix, "connection_warnings")) && (!extra_json || !strstr(extra_json, "ent_cat")))
    payload += F(",\"ent_cat\":\"diagnostic\"");
  if (!extra_json || !strstr(extra_json, "\"icon\"")) {
    const char* unit = extra_json && strstr(extra_json, "\"unit_of_meas\":\"°C\"") ? "°C" :
      extra_json && strstr(extra_json, "\"unit_of_meas\":\"%\"") ? "%" : nullptr;
    payload += F(",\"icon\":\""); payload += ha_entity_icon(suffix, component, unit); payload += '"';
  }
  payload += F(",\"dev\":");
  payload += mqtt_module_device_json(m);
  payload += F("}");

  mqtt_manifest_note_entity(m.addr, component, suffix);
  if (!mqtt_publish_measured(mqtt_discovery_topic(component, master_device_id, full_suffix).c_str(), payload.c_str(), true))
    mqtt_discovery_publish_failed = true;
}

static void mqtt_clear_module_entity(uint8_t addr, const char* component, const char* suffix) {
  char full_suffix[96];
  snprintf(full_suffix, sizeof(full_suffix), "mod_%02X_%s", addr, suffix);
  if (!mqtt_publish_measured(mqtt_discovery_topic(component, master_device_id, full_suffix).c_str(), "", true))
    mqtt_discovery_publish_failed = true;
}

struct MqttJbcCleanupState {
  uint64_t uid = 0;
  uint32_t signature = 0;
  uint16_t cursor = 0;
  uint8_t addr = 0;
  bool observed = false;
  bool active = false;
  bool complete = false;
};

static MqttJbcCleanupState mqtt_jbc_cleanup[ModuleRegistry::MAX_MODULES];
static const uint16_t MQTT_JBC_STATIC_CANDIDATES = 256U * 2U;
static const uint16_t MQTT_JBC_COUNTER_CANDIDATES = 4U * HA_JBC_COUNTER_COUNT;
static const uint16_t MQTT_JBC_CLEANUP_CANDIDATES =
  MQTT_JBC_STATIC_CANDIDATES + MQTT_JBC_COUNTER_CANDIDATES + 3U * HA_JBC_CONTROL_COUNT;

static bool mqtt_jbc_cleanup_candidate(uint16_t cursor, MqttManifestEntity& entity) {
  entity = MqttManifestEntity();
  if (cursor < MQTT_JBC_STATIC_CANDIDATES) {
    entity.key = (uint8_t)(cursor / 2U);
    const char* suffix = mqtt_manifest_static_suffix(entity.key);
    if (!suffix || strncmp(suffix, "jbc_", 4)) return false;
    entity.component = cursor % 2U ? MQTT_MAN_COMP_BINARY_SENSOR : MQTT_MAN_COMP_SENSOR;
  } else if ((cursor -= MQTT_JBC_STATIC_CANDIDATES) < MQTT_JBC_COUNTER_CANDIDATES) {
    entity.component = MQTT_MAN_COMP_SENSOR;
    entity.kind = (uint8_t)(MQTT_MAN_ENTITY_COUNTER_P1 + cursor / HA_JBC_COUNTER_COUNT);
    entity.key = (uint8_t)(cursor % HA_JBC_COUNTER_COUNT);
  } else {
    cursor -= MQTT_JBC_COUNTER_CANDIDATES;
    if (cursor >= 3U * HA_JBC_CONTROL_COUNT) return false;
    const uint8_t components[] = {MQTT_MAN_COMP_NUMBER, MQTT_MAN_COMP_SWITCH, MQTT_MAN_COMP_SELECT};
    entity.component = components[cursor % 3U];
    entity.kind = MQTT_MAN_ENTITY_JBC_CONTROL;
    entity.key = (uint8_t)(cursor / 3U);
  }
  return true;
}

static bool mqtt_jbc_cleanup_ready(const ModuleRecord& m) {
  const JbcUsbCoreState core = jbc_usb_core_state(m);
  return m.online && core.valid && (!core.linked ||
    (core.family != JBC_USB_CORE_UNKNOWN && core.port_count > 0));
}

static uint32_t mqtt_jbc_cleanup_signature(const ModuleRecord& m, const MqttManifestModule& module) {
  uint32_t hash = 2166136261UL;
  const JbcUsbCoreState core = jbc_usb_core_state(m);
  hash = (hash ^ (core.linked ? 1U : 0U)) * 16777619UL;
  hash = (hash ^ core.family) * 16777619UL;
  hash = (hash ^ core.port_count) * 16777619UL;
  hash = (hash ^ m.jbc_usb_command_protocol) * 16777619UL;
  hash = (hash ^ m.jbc_usb_model_version) * 16777619UL;
  const char* roots[] = {mqtt_manifest_current->discovery_prefix, mqtt_manifest_current->device_id,
    m.jbc_usb_model, m.jbc_usb_model_type};
  for (const char* root : roots) {
    do { hash = (hash ^ (uint8_t)*root) * 16777619UL; } while (*root++);
  }
  for (uint8_t i = 0; i < module.entity_count; ++i) {
    const MqttManifestEntity& e = module.entities[i];
    hash = (hash ^ e.component) * 16777619UL;
    hash = (hash ^ e.kind) * 16777619UL;
    hash = (hash ^ e.key) * 16777619UL;
  }
  return hash;
}

static bool mqtt_jbc_station_entity(const MqttManifestEntity& entity) {
  if (entity.kind == MQTT_MAN_ENTITY_JBC_CONTROL ||
      (entity.kind >= MQTT_MAN_ENTITY_COUNTER_P1 && entity.kind <= MQTT_MAN_ENTITY_COUNTER_P4)) return true;
  const char* suffix = entity.kind == MQTT_MAN_ENTITY_STATIC ? mqtt_manifest_static_suffix(entity.key) : nullptr;
  return suffix && !strncmp(suffix, "jbc_", 4);
}

static void mqtt_jbc_cleanup_schedule() {
  if (!mqtt_manifest_current) return;
  for (uint8_t i = 0; i < ModuleRegistry::MAX_MODULES; ++i) {
    MqttJbcCleanupState& state = mqtt_jbc_cleanup[i];
    if (i >= master_read_registry().count()) { state = MqttJbcCleanupState(); continue; }
    const ModuleRecord& m = master_read_registry().at(i);
    if (m.type != MODULE_JBC_USB && !(m.caps & CAP_JBC_USB)) {
      state = MqttJbcCleanupState(); continue;
    }
    MqttManifestModule* desired = mqtt_manifest_find_module(*mqtt_manifest_current, m.addr);
    if (!desired) continue;
    bool confirmed = false;
    if (state.uid != m.uid || state.addr != m.addr) state = MqttJbcCleanupState();
    state.uid = m.uid; state.addr = m.addr;
    if (mqtt_jbc_cleanup_ready(m)) {
      const uint32_t signature = mqtt_jbc_cleanup_signature(m, *desired);
      if (state.observed && state.signature == signature) {
        confirmed = true;
        if (!state.complete) state.active = true;
      } else {
        state.signature = signature; state.observed = true;
        state.cursor = 0; state.active = false; state.complete = false;
      }
    } else {
      state.observed = false; state.active = false;
    }
    // An online module can confirm station absence. Missing module/detail
    // reports cannot; both connected and empty inventories must match twice.
    if (!confirmed && mqtt_manifest_previous_valid) {
      const MqttManifestModule* previous =
        mqtt_manifest_find_module_const(*mqtt_manifest_previous, m.addr);
      if (previous) {
        MqttManifestModule preserved;
        preserved.addr = m.addr;
        // Preserve only station-specific definitions. Common diagnostics must
        // still follow current settings, e.g. heap removal outside developer mode.
        for (uint8_t pass = 0; pass < 2; ++pass) {
          const MqttManifestModule& source = pass ? *previous : *desired;
          for (uint8_t e = 0; e < source.entity_count; ++e) {
            const MqttManifestEntity& entity = source.entities[e];
            if (mqtt_jbc_station_entity(entity) != (pass != 0)) continue;
            if (preserved.entity_count == MQTT_HA_MANIFEST_MAX_ENTITIES) {
              mqtt_discovery_publish_failed = true;
              return;
            }
            preserved.entities[preserved.entity_count++] = entity;
          }
        }
        *desired = preserved;
      }
    }
  }
}

static void mqtt_jbc_cleanup_tick() {
  if (!mqtt_ha_discovery || !mqtt_client.connected() || !mqtt_discovery_published ||
      !mqtt_manifest_current || mqtt_manifest_capture_active) return;
  uint8_t checked = 0, sent = 0;
  for (uint8_t i = 0; i < master_read_registry().count() && checked < 32 && sent < 2; ++i) {
    MqttJbcCleanupState& state = mqtt_jbc_cleanup[i];
    if (!state.active) continue;
    const ModuleRecord& m = master_read_registry().at(i);
    const MqttManifestModule* desired = mqtt_manifest_find_module_const(*mqtt_manifest_current, m.addr);
    if (state.uid != m.uid || state.addr != m.addr || !mqtt_jbc_cleanup_ready(m) ||
        !desired || state.signature != mqtt_jbc_cleanup_signature(m, *desired)) {
      state.active = false; state.observed = false; continue;
    }
    while (state.cursor < MQTT_JBC_CLEANUP_CANDIDATES && checked < 32 && sent < 2) {
      MqttManifestEntity entity;
      ++checked;
      if (mqtt_jbc_cleanup_candidate(state.cursor, entity) &&
          !mqtt_manifest_module_contains(desired, entity)) {
        if (!mqtt_manifest_clear_discovery_entity(*mqtt_manifest_current, m.addr, entity)) return;
        ++sent;
      }
      ++state.cursor;
    }
    if (state.cursor == MQTT_JBC_CLEANUP_CANDIDATES) {
      state.active = false; state.complete = true;
    }
  }
}

static bool mqtt_jbc_cleanup_needs_confirmation() {
  for (const MqttJbcCleanupState& state : mqtt_jbc_cleanup) {
    if (state.observed && !state.active && !state.complete) return true;
  }
  return false;
}

static void mqtt_clear_module_state(uint8_t addr) {
  // Remove retained module values. Availability is handled separately so stale
  // Home-Assistant entities never stay available when a module disappears.
  mqtt_publish_measured(mqtt_module_topic(addr, "state").c_str(), "", true);
}

static void mqtt_publish_module_offline(uint8_t addr) {
  if (!mqtt_client.connected()) return;
  mqtt_publish_module_availability(addr, false);
  char json[80];
  snprintf(json, sizeof(json), "{\"addr\":%u,\"online\":false}", (unsigned)addr);
  mqtt_publish_measured(mqtt_module_topic(addr, "state").c_str(), json, true);
}

static void mqtt_publish_all_availability_offline() {
  MasterReadScope read;
  if (!read) return;
  MqttConfigGuard guard;
  if (!guard.locked()) return;
  if (!mqtt_client.connected()) return;
  const String root = mqtt_session_topic_root.length() ? mqtt_session_topic_root : mqtt_topic_path("");
  mqtt_publish_measured((root + "status").c_str(), "offline", true);
  for (uint8_t i = 0; i < master_read_registry().count(); ++i) {
    const uint8_t addr = master_read_registry().at(i).addr;
    char path[40], json[80];
    snprintf(path, sizeof(path), "module/%02X/status", addr);
    mqtt_publish_measured((root + path).c_str(), "offline", true);
    snprintf(path, sizeof(path), "module/%02X/state", addr);
    snprintf(json, sizeof(json), "{\"addr\":%u,\"online\":false}", (unsigned)addr);
    mqtt_publish_measured((root + path).c_str(), json, true);
  }
  mqtt_client_loop_measured();
}

static bool mqtt_registry_has_addr(uint8_t addr) {
  for (uint8_t i = 0; i < master_read_registry().count(); ++i) {
    if (master_read_registry().at(i).addr == addr) return true;
  }
  return false;
}
static bool mqtt_registry_has_online_addr(uint8_t addr) {
  for (uint8_t i = 0; i < master_read_registry().count(); ++i) {
    const ModuleRecord& m = master_read_registry().at(i);
    if (m.addr == addr && m.online) return true;
  }
  return false;
}


static void mqtt_cleanup_tick() {
  mqtt_jbc_cleanup_tick();
  if (!mqtt_ha_discovery ||
      !mqtt_client.connected() ||
      !mqtt_discovery_published ||
      !mqtt_manifest_cleanup_active ||
      !mqtt_manifest_previous_valid ||
      !mqtt_manifest_previous ||
      !mqtt_manifest_current) {
    return;
  }

  const uint8_t max_topics_per_tick = 10;
  uint8_t sent = 0;

  while (sent < max_topics_per_tick &&
         mqtt_manifest_cleanup_active &&
         mqtt_client.connected()) {
    if (mqtt_manifest_cleanup_module >= mqtt_manifest_previous->module_count) {
      mqtt_manifest_finish_cleanup();
      break;
    }

    const MqttManifestModule& old_module =
      mqtt_manifest_previous->modules[mqtt_manifest_cleanup_module];
    const MqttManifestModule* current_module =
      mqtt_manifest_find_module_const(*mqtt_manifest_current, old_module.addr);

    // Stage 0: delete only discovery entities that really disappeared or
    // changed component/type.
    if (mqtt_manifest_cleanup_stage == 0) {
      if (mqtt_manifest_cleanup_entity < old_module.entity_count) {
        const MqttManifestEntity& old_entity =
          old_module.entities[mqtt_manifest_cleanup_entity];

        if (!mqtt_manifest_module_contains(current_module, old_entity)) {
          if (!mqtt_manifest_clear_discovery_entity(
                *mqtt_manifest_previous, old_module.addr, old_entity)) {
            break; // retry this exact retained clear on the next MQTT tick
          }
          ++sent;
        }

        ++mqtt_manifest_cleanup_entity;
        continue;
      }

      mqtt_manifest_cleanup_stage = 1;
      continue;
    }

    const bool base_changed =
      strcmp(
        mqtt_manifest_previous->base_topic,
        mqtt_manifest_current->base_topic) != 0;
    const bool removed_from_registry =
      !current_module && !mqtt_registry_has_addr(old_module.addr);
    const bool clear_old_values = base_changed || removed_from_registry;

    // Stage 1/2: clear retained module state/status only when the address was
    // actually removed, or when the MQTT base namespace changed. Offline
    // remembered modules deliberately keep their retained offline values.
    if (mqtt_manifest_cleanup_stage == 1) {
      if (clear_old_values) {
        if (!mqtt_manifest_clear_old_module_value(
              *mqtt_manifest_previous, old_module.addr, "state")) {
          break;
        }
        ++sent;
      }
      mqtt_manifest_cleanup_stage = 2;
      continue;
    }

    if (mqtt_manifest_cleanup_stage == 2) {
      if (clear_old_values) {
        if (!mqtt_manifest_clear_old_module_value(
              *mqtt_manifest_previous, old_module.addr, "status")) {
          break;
        }
        if (removed_from_registry && !base_changed) mqtt_availability_cache.forget(old_module.addr);
        ++sent;
      }
      mqtt_manifest_cleanup_stage = 3;
      continue;
    }

    ++mqtt_manifest_cleanup_module;
    mqtt_manifest_cleanup_entity = 0;
    mqtt_manifest_cleanup_stage = 0;
  }
}


static String mqtt_jbc_hex_error(const char* prefix, uint16_t value, uint8_t width = 2) {
  char buf[24];
  if (width <= 2) snprintf(buf, sizeof(buf), "%s0x%02X", prefix, (unsigned)(value & 0xFFU));
  else snprintf(buf, sizeof(buf), "%s0x%04X", prefix, (unsigned)value);
  return String(buf);
}

static String mqtt_jbc_station_error_text(bool valid, uint16_t value) {
  if (!valid) return String("-");
  if (value == 0) return String("OK");
  const char* known = jbc_usb_core_known_station_error_name(value);
  return known ? String(known) : mqtt_jbc_hex_error("ERROR_", value, 4);
}

static String mqtt_jbc_tool_name(uint8_t family, const char* model, uint8_t raw_tool) {
  const uint8_t generic = jbc_usb_core_generic_tool_id(family, model, raw_tool);
  if (!generic) return String(mqtt_txt("Kein Werkzeug", "No tool"));
  const char* known = jbc_usb_core_known_tool_name(generic);
  if (known) return String(known);
  char buf[8];
  snprintf(buf, sizeof(buf), "0x%02X", (unsigned)generic);
  return String(buf);
}

static String mqtt_jbc_tool_error_text(uint8_t family, bool valid, uint8_t raw_error) {
  if (!valid) return String("-");
  const uint8_t code = jbc_usb_core_tool_error_code(family, raw_error);
  if (code == 0) return String("OK");
  const char* known = jbc_usb_core_known_tool_error_name(code);
  return known ? String(known) : mqtt_jbc_hex_error("ERROR_", code);
}

static const char* mqtt_jbc_state_text(uint8_t state) {
  if (state == JBC_USB_STATE_NO_TOOL) return mqtt_txt("KEIN TOOL", "NO TOOL");
  return jbc_usb_core_state_name(state);
}

static const char* mqtt_jbc_core_cl_mode(uint8_t mode) {
  switch (mode) {
    case 1: return "DETECTION";
    case 2: return "CONTINUOUS";
    case 4: return "CALIBRATING";
    default: return "UNKNOWN";
  }
}

static const char* mqtt_jbc_core_fe_level(uint8_t level) {
  switch (level) {
    case 0: return "HIGH";
    case 1: return "MEDIUM";
    case 2: return "LOW";
    case 3: return "CUSTOM";
    default: return "UNKNOWN";
  }
}

static String mqtt_jbc_future_mode_text(uint8_t mode) {
  if (mode == (uint8_t)'S') return String("SLEEP");
  if (mode == (uint8_t)'H') return String("HIBERNATION");
  if (mode == (uint8_t)'N' || mode == 0) return String("NONE");
  char raw[8];
  snprintf(raw, sizeof(raw), "0x%02X", (unsigned)mode);
  return String(raw);
}

static String mqtt_jbc_port_suffix(uint8_t port, const char* leaf) {
  String out = F("jbc_p");
  out += (uint8_t)(port + 1U);
  out += '_';
  out += leaf;
  return out;
}

static String mqtt_jbc_port_name(const String& base, uint8_t port, const char* de, const char* en) {
  String out = base;
  out += F(" Port ");
  out += (uint8_t)(port + 1U);
  out += ' ';
  out += mqtt_txt(de, en);
  return out;
}


static void mqtt_publish_jbc_usb_control_discovery(const ModuleRecord& m) {
  for (uint8_t id = 0; id < HA_JBC_CONTROL_COUNT; ++id) {
    HaJbcControl control;
    if (!ha_jbc_control(m, id, web_is_german(), control)) continue;
    char suffix[20], tpl[128];
    snprintf(suffix, sizeof(suffix), "jbc_cfg_%u", id);
    if (!strcmp(control.component, "switch"))
      snprintf(tpl, sizeof(tpl), "{{ 'ON' if value_json.%s > 0 else 'OFF' }}", suffix);
    else if (!strcmp(control.component, "select"))
      snprintf(tpl, sizeof(tpl), "{{ 'Level ' ~ ((value_json.%s | int) + 1) }}", suffix);
    else snprintf(tpl, sizeof(tpl), "{{ value_json.%s }}", suffix);
    String extra = F(",\"icon\":\""); extra += control.icon; extra += '"';
    if (!strcmp(control.component, "switch")) extra += F(",\"pl_on\":\"ON\",\"pl_off\":\"OFF\",\"stat_on\":\"ON\",\"stat_off\":\"OFF\"");
    else if (!strcmp(control.component, "select")) extra += F(",\"options\":[\"Level 1\",\"Level 2\",\"Level 3\"]");
    else {
      extra += F(",\"min\":"); extra += control.minimum; extra += F(",\"max\":"); extra += control.maximum;
      extra += F(",\"step\":"); extra += control.step; extra += F(",\"mode\":\"box\",\"unit_of_meas\":\""); extra += control.unit; extra += '"';
    }
    mqtt_publish_module_entity(m, control.component, suffix, control.name, tpl, extra.c_str(), mqtt_module_command_leaf(m.addr, suffix));
  }
}

static void mqtt_publish_jbc_usb_core_discovery(const ModuleRecord& m, const String& base) {
  const JbcUsbCoreState c = jbc_usb_core_state(m);
  mqtt_publish_module_entity(m, "binary_sensor", "jbc_link", base + String(mqtt_txt(" JBC Verbindung", " JBC Link")), "{{ 'ON' if value_json.jbc_link else 'OFF' }}", ",\"dev_cla\":\"connectivity\"");
  mqtt_publish_module_entity(m, "binary_sensor", "work", base + String(mqtt_txt(" Work", " Work")), "{{ 'ON' if value_json.work_active else 'OFF' }}", ",\"icon\":\"mdi:soldering-iron\"");
  mqtt_publish_module_entity(m, "binary_sensor", "stand", base + String(mqtt_txt(" Stand", " Stand")), "{{ 'ON' if value_json.stand_active else 'OFF' }}", ",\"icon\":\"mdi:car-brake-parking\"");
  if (m.online && c.valid && !c.linked) return;
  mqtt_publish_jbc_usb_control_discovery(m);
  mqtt_publish_module_entity(m, "sensor", "jbc_station_name", base + String(mqtt_txt(" Stationsname", " Station name")), "{{ value_json.jbc_station_name }}", ",\"ent_cat\":\"diagnostic\"");
  mqtt_publish_module_entity(m, "sensor", "jbc_port_count", base + " Ports", "{{ value_json.jbc_port_count }}");
  mqtt_publish_module_entity(m, "sensor", "jbc_model", base + String(mqtt_txt(" Stationsmodell", " Station model")), "{{ value_json.jbc_model }}");
  mqtt_publish_module_entity(m, "sensor", "jbc_family", base + String(mqtt_txt(" Gerätefamilie", " Device family")), "{{ value_json.jbc_family }}");
  mqtt_publish_module_entity(m, "sensor", "jbc_station_error", base + String(mqtt_txt(" Stationsfehler", " Station error")), "{{ value_json.jbc_station_error_text }}", ",\"icon\":\"mdi:alert-circle-outline\"");
  mqtt_publish_module_entity(m, "sensor", "jbc_connect_mode", base + String(mqtt_txt(" Verbindungsmodus", " Connection mode")), "{{ value_json.jbc_connect_mode }}");

  for (uint8_t i = 0; i < c.port_count && i < 4; ++i) {
    const String state_suffix = mqtt_jbc_port_suffix(i, "state");
    mqtt_publish_module_entity(m, "sensor", state_suffix.c_str(), mqtt_jbc_port_name(base, i, "Status", "State"), (String("{{ value_json.") + state_suffix + " }}").c_str());
    if (c.family == JBC_USB_CORE_SOLD || c.family == JBC_USB_CORE_HA) {
      const String tool_suffix = mqtt_jbc_port_suffix(i, "tool");
      const String tool_key = tool_suffix + "_name";
      mqtt_publish_module_entity(m, "sensor", tool_suffix.c_str(), mqtt_jbc_port_name(base, i, "Werkzeug", "Tool"), (String("{{ value_json.") + tool_key + " }}").c_str(), ",\"icon\":\"mdi:soldering-iron\"");
    }
    const String error_suffix = mqtt_jbc_port_suffix(i, "error");
    const String error_key = error_suffix + "_text";
    mqtt_publish_module_entity(m, "sensor", error_suffix.c_str(), mqtt_jbc_port_name(base, i, "Fehler", "Error"), (String("{{ value_json.") + error_key + " }}").c_str(), ",\"icon\":\"mdi:alert-circle-outline\"");

    if (c.family == JBC_USB_CORE_SOLD || c.family == JBC_USB_CORE_HA) {
      const String temp_suffix = mqtt_jbc_port_suffix(i, "temp_c");
      mqtt_publish_module_entity(m, "sensor", temp_suffix.c_str(), mqtt_jbc_port_name(base, i, "Temperatur", "Temperature"), (String("{{ value_json.") + temp_suffix + " }}").c_str(), ",\"unit_of_meas\":\"°C\",\"dev_cla\":\"temperature\",\"stat_cla\":\"measurement\"");
      const String set_suffix = mqtt_jbc_port_suffix(i, "set_temp_c");
      mqtt_publish_module_entity(m, "sensor", set_suffix.c_str(), mqtt_jbc_port_name(base, i, "Solltemperatur", "Set temperature"), (String("{{ value_json.") + set_suffix + " }}").c_str(), ",\"unit_of_meas\":\"°C\",\"dev_cla\":\"temperature\"");
      const String power_suffix = mqtt_jbc_port_suffix(i, "power_permille");
      mqtt_publish_module_entity(m, "sensor", power_suffix.c_str(), mqtt_jbc_port_name(base, i, "Leistung", "Power"), (String("{{ (value_json.") + power_suffix + " | int / 10) | round(1) }}").c_str(), ",\"unit_of_meas\":\"%\",\"stat_cla\":\"measurement\"");
      if (c.family == JBC_USB_CORE_SOLD) {
        const String future_suffix = mqtt_jbc_port_suffix(i, "future_mode");
        mqtt_publish_module_entity(m, "sensor", future_suffix.c_str(), mqtt_jbc_port_name(base, i, "Nächster Modus", "Next mode"), (String("{{ value_json.") + future_suffix + " }}").c_str(), ",\"icon\":\"mdi:progress-clock\"");
        const String countdown_suffix = mqtt_jbc_port_suffix(i, "transition_countdown_s");
        mqtt_publish_module_entity(m, "sensor", countdown_suffix.c_str(), mqtt_jbc_port_name(base, i, "Zeit bis Moduswechsel", "Time to mode change"), (String("{% set s = value_json.") + countdown_suffix + " | int(0) %}{{ '%d min %02d s' | format(s // 60, s % 60) }}").c_str(), ",\"icon\":\"mdi:timer-sand\"");
      } else if (c.family == JBC_USB_CORE_HA) {
        const String flow_suffix = mqtt_jbc_port_suffix(i, "flow_permille");
        mqtt_publish_module_entity(m, "sensor", flow_suffix.c_str(), mqtt_jbc_port_name(base, i, "Luftstrom", "Flow"), (String("{{ (value_json.") + flow_suffix + " | int / 10) | round(1) }}").c_str(), ",\"unit_of_meas\":\"%\",\"stat_cla\":\"measurement\"");
        const String selected_flow = mqtt_jbc_port_suffix(i, "set_flow_permille");
        mqtt_publish_module_entity(m, "sensor", selected_flow.c_str(), mqtt_jbc_port_name(base, i, "Soll-Luftstrom", "Set flow"), (String("{{ (value_json.") + selected_flow + " | int / 10) | round(1) }}").c_str(), ",\"unit_of_meas\":\"%\",\"stat_cla\":\"measurement\"");
        const String stop_suffix = mqtt_jbc_port_suffix(i, "time_to_stop_ds");
        mqtt_publish_module_entity(m, "sensor", stop_suffix.c_str(), mqtt_jbc_port_name(base, i, "Time to stop", "Time to stop"), (String("{% set ds = value_json.") + stop_suffix + " | int(0) %}{% set s = (ds + 9) // 10 %}{{ '%d min %02d s' | format(s // 60, s % 60) }}").c_str(), ",\"icon\":\"mdi:timer-sand\"");
      }
    }
  }

  for (uint8_t port = 0; port < c.port_count && port < 4; ++port) {
    for (size_t index = 0; index < HA_JBC_COUNTER_COUNT; ++index) {
      const HaJbcCounterDef& def = HA_JBC_COUNTERS[index];
      if (!ha_jbc_counter_supported(m.jbc_usb_ports[port], c.family, def)) continue;
      const String suffix = mqtt_jbc_port_suffix(port, def.key);
      String extra = ",\"ent_cat\":\"diagnostic\",\"icon\":\"mdi:";
      extra += def.unit ? "timer-outline\"" : "counter\"";
      String tpl = String("{{ value_json.") + suffix + " }}";
      if (def.unit) {
        tpl = String("{% set m = value_json.") + suffix + " | int(0) %}{% set d = m // 1440 %}{% set h = (m % 1440) // 60 %}{% set r = m % 60 %}{{ (((d ~ 'd ') if d else '') ~ ((h ~ 'h ') if h else '') ~ ((r ~ 'm') if r or not (d or h) else '')) | trim }}";
        extra += ",\"json_attr_t\":\""; extra += mqtt_module_topic(m.addr, "state");
        extra += "\",\"json_attr_tpl\":\"{{ {'counter_minutes': value_json."; extra += suffix; extra += " | int(0)} | tojson }}\"";
      }
      mqtt_publish_module_entity(m, "sensor", suffix.c_str(), mqtt_jbc_port_name(base, port, def.de, def.en),
        tpl.c_str(), extra.c_str());
    }
  }

  if (c.family == JBC_USB_CORE_CL) {
    mqtt_publish_module_entity(m, "sensor", "jbc_cleaner_mode", base + String(mqtt_txt(" Reinigungsmodus", " Cleaner mode")), "{{ value_json.jbc_cleaner_mode }}");
    mqtt_publish_module_entity(m, "binary_sensor", "jbc_motors", base + String(mqtt_txt(" Motoren", " Motors")), "{{ 'ON' if value_json.jbc_motors else 'OFF' }}", ",\"icon\":\"mdi:fan\"");
    mqtt_publish_module_entity(m, "binary_sensor", "jbc_door", base + String(mqtt_txt(" Tür offen", " Door open")), "{{ 'ON' if value_json.jbc_door_open else 'OFF' }}", ",\"dev_cla\":\"door\"");
  } else if (c.family == JBC_USB_CORE_PH) {
    for (uint8_t tc = 0; tc < 4; ++tc) {
      String suffix = F("jbc_tc"); suffix += (uint8_t)(tc + 1U); suffix += F("_temp_c");
      String name = base + F(" TC"); name += (uint8_t)(tc + 1U); name += String(mqtt_txt(" Temperatur", " Temperature"));
      mqtt_publish_module_entity(m, "sensor", suffix.c_str(), name, (String("{{ value_json.") + suffix + " }}").c_str(), ",\"unit_of_meas\":\"°C\",\"dev_cla\":\"temperature\",\"stat_cla\":\"measurement\"");
      suffix = F("jbc_tc"); suffix += (uint8_t)(tc + 1U); suffix += F("_set_temp_c");
      name = base + F(" TC"); name += (uint8_t)(tc + 1U); name += String(mqtt_txt(" Solltemperatur", " Set temperature"));
      mqtt_publish_module_entity(m, "sensor", suffix.c_str(), name, (String("{{ value_json.") + suffix + " }}").c_str(), ",\"unit_of_meas\":\"°C\",\"dev_cla\":\"temperature\",\"ent_cat\":\"diagnostic\"");
    }
    mqtt_publish_module_entity(m, "binary_sensor", "jbc_heater", base + String(mqtt_txt(" Heizung", " Heater")), "{{ 'ON' if value_json.jbc_heater else 'OFF' }}", ",\"icon\":\"mdi:radiator\"");
    mqtt_publish_module_entity(m, "sensor", "jbc_selected_power", base + String(mqtt_txt(" Sollleistung", " Selected power")), "{{ (value_json.jbc_selected_power_permille | int / 10) | round(1) }}", ",\"unit_of_meas\":\"%\"");
    mqtt_publish_module_entity(m, "sensor", "jbc_active_zones", base + String(mqtt_txt(" Aktive Zonen", " Active zones")), "{{ value_json.jbc_active_zones }}");
    mqtt_publish_module_entity(m, "sensor", "jbc_time_to_stop", base + String(" Time to stop"), "{% set ds = value_json.jbc_time_to_stop_ds | int(0) %}{% set s = (ds + 9) // 10 %}{{ '%d min %02d s' | format(s // 60, s % 60) }}", ",\"icon\":\"mdi:timer-sand\"");
  } else if (c.family == JBC_USB_CORE_FE) {
    mqtt_publish_module_entity(m, "sensor", "jbc_suction_level", base + String(mqtt_txt(" Absaugstufe", " Suction level")), "{{ value_json.jbc_suction_level }}");
    mqtt_publish_module_entity(m, "binary_sensor", "jbc_continuous", base + String(mqtt_txt(" Dauerabsaugung", " Continuous suction")), "{{ 'ON' if value_json.jbc_continuous else 'OFF' }}", ",\"icon\":\"mdi:fan\"");
    mqtt_publish_module_entity(m, "binary_sensor", "jbc_intake_work", base + String(mqtt_txt(" WORK Ansaugung", " WORK intake")), "{{ 'ON' if value_json.jbc_intake_work else 'OFF' }}");
    mqtt_publish_module_entity(m, "binary_sensor", "jbc_intake_stand", base + String(mqtt_txt(" STAND Ansaugung", " STAND intake")), "{{ 'ON' if value_json.jbc_intake_stand else 'OFF' }}");
  } else if (c.family == JBC_USB_CORE_SF) {
    mqtt_publish_module_entity(m, "binary_sensor", "jbc_feeding", base + String(mqtt_txt(" Zinnzufuhr", " Feeding")), "{{ 'ON' if value_json.jbc_feeding else 'OFF' }}", ",\"icon\":\"mdi:ray-start-arrow\"");
    mqtt_publish_module_entity(m, "sensor", "jbc_program", base + String(mqtt_txt(" Programm", " Program")), "{{ value_json.jbc_program }}");
    mqtt_publish_module_entity(m, "sensor", "jbc_speed", base + String(mqtt_txt(" Geschwindigkeit", " Speed")), "{{ (value_json.jbc_speed_tenth_mm_s | int / 10) | round(1) }}", ",\"unit_of_meas\":\"mm/s\",\"stat_cla\":\"measurement\"");
    mqtt_publish_module_entity(m, "sensor", "jbc_length", base + String(mqtt_txt(" Länge", " Length")), "{{ (value_json.jbc_length_tenth_mm | int / 10) | round(1) }}", ",\"unit_of_meas\":\"mm\"");
    mqtt_publish_module_entity(m, "binary_sensor", "jbc_tool_enabled", base + String(mqtt_txt(" Werkzeug aktiviert", " Tool enabled")), "{{ 'ON' if value_json.jbc_tool_enabled else 'OFF' }}");
  }
}


static void mqtt_publish_module_discovery(const ModuleRecord& m) {
  const uint8_t addr = m.addr;
  const String base = "";
  mqtt_publish_module_entity(m, "binary_sensor", "online", base + String(mqtt_txt(" Verbindung", " Connection")), "{{ 'ON' if value_json.online else 'OFF' }}", ",\"dev_cla\":\"connectivity\"");
  mqtt_publish_module_entity(m, "sensor", "firmware", base + String(mqtt_txt(" Firmware", " Firmware")), "{{ value_json.fw }}");
  mqtt_publish_module_entity(m, "sensor", "serial_number", base + String(mqtt_txt(" Seriennummer", " Serial number")), "{{ value_json.uid }}", ",\"ent_cat\":\"diagnostic\",\"icon\":\"mdi:barcode\"");
  mqtt_publish_module_entity(m, "sensor", "cpu", base + String(mqtt_txt(" CPU", " CPU")), "{{ value_json.cpu }}", ",\"unit_of_meas\":\"%\",\"stat_cla\":\"measurement\"");
  mqtt_publish_module_entity(m, "sensor", "heap", base + String(mqtt_txt(" Heap", " Heap")), "{{ value_json.heap_kb }}", ",\"unit_of_meas\":\"KiB\",\"dev_cla\":\"data_size\",\"stat_cla\":\"measurement\"");
  mqtt_publish_module_entity(m, "sensor", "uptime", base + String(mqtt_txt(" Laufzeit", " Uptime")), "{{ value_json.uptime_text }}");
  mqtt_publish_module_entity(m, "sensor", "heap_min", base + String(mqtt_txt(" Minimaler freier Heap", " Minimum free heap")), "{{ value_json.heap_min_kb }}", ",\"unit_of_meas\":\"KiB\",\"dev_cla\":\"data_size\",\"stat_cla\":\"measurement\"");
  mqtt_publish_module_entity(m, "sensor", "loop_max", base + String(mqtt_txt(" Maximale Loop-Zeit", " Maximum loop time")), "{{ value_json.loop_ms }}", ",\"unit_of_meas\":\"ms\",\"stat_cla\":\"measurement\"");
  mqtt_publish_module_entity(m, "sensor", "transport", base + String(mqtt_txt(" Transport", " Transport")), "{{ value_json.transport }}");
  mqtt_publish_module_entity(m, "binary_sensor", "eco", base + String(mqtt_txt(" Energiesparen", " Power saving")), "{{ 'ON' if value_json.eco_mode else 'OFF' }}", ",\"icon\":\"mdi:sprout\"");
  mqtt_publish_module_entity(m, "button", "reboot", base + String(mqtt_txt(" Neustart", " Restart")), nullptr, ",\"pl_prs\":\"RESTART\",\"icon\":\"mdi:restart\"", mqtt_module_command_leaf(addr, "reboot"), false);
  if (m.caps & CAP_MODULE_LOCATE)
    mqtt_publish_module_entity(m, "switch", "locate", base + String(mqtt_txt(" Lokalisierung", " Locating")), "{{ 'ON' if value_json.locate_active else 'OFF' }}", ",\"pl_on\":\"ON\",\"pl_off\":\"OFF\",\"stat_on\":\"ON\",\"stat_off\":\"OFF\",\"icon\":\"mdi:crosshairs-gps\"", mqtt_module_command_leaf(addr, "locate"));
  if (ofe_module_alarm::supportsConnectionWarning(m))
    mqtt_publish_module_entity(m, "switch", "connection_warnings", base + String(mqtt_txt(" Verbindungsüberwachung", " Connection monitoring")), "{{ 'ON' if value_json.connection_warnings_enabled else 'OFF' }}", ",\"pl_on\":\"ON\",\"pl_off\":\"OFF\",\"stat_on\":\"ON\",\"stat_off\":\"OFF\",\"icon\":\"mdi:lan-connect\"", mqtt_module_command_leaf(addr, "connection_warnings"));

  if (m.type == MODULE_JBC_BUS || (m.caps & CAP_JBC_BUS)) {
    mqtt_publish_module_entity(m, "binary_sensor", "jbc_link", base + String(mqtt_txt(" JBC Verbindung", " JBC Link")), "{{ 'ON' if value_json.jbc_link else 'OFF' }}", ",\"dev_cla\":\"connectivity\"");
    mqtt_publish_module_entity(m, "binary_sensor", "work", base + String(mqtt_txt(" Work", " Work")), "{{ 'ON' if value_json.work_active else 'OFF' }}", ",\"icon\":\"mdi:soldering-iron\"");
    mqtt_publish_module_entity(m, "binary_sensor", "stand", base + String(mqtt_txt(" Stand", " Stand")), "{{ 'ON' if value_json.stand_active else 'OFF' }}", ",\"icon\":\"mdi:car-brake-parking\"");
    mqtt_publish_module_entity(m, "sensor", "station", base + String(mqtt_txt(" Station", " Station")), "{{ value_json.station }}");
    mqtt_publish_module_entity(m, "sensor", "device_id", base + String(mqtt_txt(" Device ID", " Device ID")), "{{ value_json.device_id }}");
  }

  if (m.type == MODULE_JBC_USB || (m.caps & CAP_JBC_USB)) {
    mqtt_publish_jbc_usb_core_discovery(m, base);
  }

  if (m.type != MODULE_WELLER_ZERO_SMOG &&
      (m.caps & (CAP_RELAY_OUTPUT | CAP_PWM_OUTPUT | CAP_DIGITAL_OUTPUT | CAP_INPUT_KEYS)) &&
      !mqtt_module_has_descriptor(m)) {
    mqtt_publish_module_entity(m, "binary_sensor", "in1", mqtt_alias_or(m.io_in1_alias, "IN1"), "{{ 'ON' if value_json.in1 else 'OFF' }}");
    mqtt_publish_module_entity(m, "binary_sensor", "in2", mqtt_alias_or(m.io_in2_alias, "IN2"), "{{ 'ON' if value_json.in2 else 'OFF' }}");
    mqtt_publish_module_entity(m, "switch", "out1", mqtt_alias_or(m.io_out1_alias, "OUT1"), "{{ 'ON' if value_json.out1 else 'OFF' }}", ",\"pl_on\":\"ON\",\"pl_off\":\"OFF\",\"stat_on\":\"ON\",\"stat_off\":\"OFF\"", mqtt_module_command_leaf(addr, "io_out1"));
    mqtt_publish_module_entity(m, "switch", "out2", mqtt_alias_or(m.io_out2_alias, "OUT2"), "{{ 'ON' if value_json.out2 else 'OFF' }}", ",\"pl_on\":\"ON\",\"pl_off\":\"OFF\",\"stat_on\":\"ON\",\"stat_off\":\"OFF\"", mqtt_module_command_leaf(addr, "io_out2"));
    if (m.caps & (CAP_RELAY_OUTPUT | CAP_PWM_OUTPUT))
      mqtt_publish_module_entity(m, "switch", "relay_fan", mqtt_alias_or(m.io_main_alias, "Relay/Fan"), "{{ 'ON' if value_json.enabled else 'OFF' }}", ",\"pl_on\":\"ON\",\"pl_off\":\"OFF\",\"stat_on\":\"ON\",\"stat_off\":\"OFF\",\"icon\":\"mdi:fan\"", mqtt_module_command_leaf(addr, "relay_fan"));
    if (m.caps & CAP_PWM_OUTPUT)
      mqtt_publish_module_entity(m, "number", "power", base + String(mqtt_txt(" Leistung", " Power")), "{{ value_json.power_pct }}", ",\"min\":10,\"max\":100,\"step\":1,\"mode\":\"slider\",\"unit_of_meas\":\"%\",\"icon\":\"mdi:fan\"", mqtt_module_command_leaf(addr, "output_power"));
    if (m.caps & CAP_TACHO_INPUT)
      mqtt_publish_module_entity(m, "sensor", "rpm", base + String(mqtt_txt(" RPM", " RPM")), "{{ value_json.rpm }}", ",\"unit_of_meas\":\"rpm\",\"stat_cla\":\"measurement\"");
  }

  if ((m.type == MODULE_FAN_IO || m.type == MODULE_FAN_IO_PRO) && (m.caps & (CAP_RELAY_OUTPUT | CAP_PWM_OUTPUT)))
    mqtt_publish_module_entity(m, "sensor", "fault", base + String(mqtt_txt(" Fehler", " Fault")), "{{ value_json.fault }}");

  if (mqtt_module_has_fanio_filter_telemetry(m)) {
    const uint8_t filter_mode = mqtt_fanio_filter_mode(m);
    const bool runtime_enabled = filter_mode == 1 || filter_mode == 3;
    const bool pressure_enabled = filter_mode == 2 || filter_mode == 3;
    if (filter_mode) {
      mqtt_publish_module_entity(m, "sensor", "filter_mode", base + String(mqtt_txt(" Filtermodus", " Filter mode")), "{{ value_json.fanio_filter_mode_text }}", ",\"icon\":\"mdi:tune-variant\"");
    }
    if (pressure_enabled) {
      mqtt_publish_module_entity(m, "sensor", "filter_saturation", base + String(mqtt_txt(" Filter", " Filter")), "{{ value_json.fanio_filter_saturation_pct }}", ",\"unit_of_meas\":\"%\",\"stat_cla\":\"measurement\",\"icon\":\"mdi:air-filter\"");
      mqtt_publish_module_entity(m, "sensor", "filter_pressure", base + String(mqtt_txt(" Druck", " Pressure")), "{{ value_json.fanio_filter_pressure_raw }}", ",\"icon\":\"mdi:gauge\"");
    }
    if (runtime_enabled) {
      mqtt_publish_module_entity(m, "button", "reset_filter", base + String(mqtt_txt(" Filterbetriebszeit zurücksetzen", " Reset filter operating time")), nullptr, ",\"pl_prs\":\"RESET\",\"icon\":\"mdi:air-filter\"", mqtt_module_command_leaf(addr, "fanio_reset_filter"), false);
      mqtt_publish_module_entity(m, "sensor", "filter_lifetime", base + String(mqtt_txt(" Filter-Wechselintervall", " Filter replacement interval")), "{{ value_json.fanio_filter_lifetime_text }}", ",\"icon\":\"mdi:calendar-sync\"");
      mqtt_publish_module_entity(m, "sensor", "filter_runtime", base + String(mqtt_txt(" Filterbetriebszeit", " Filter operating time")), "{{ value_json.fanio_filter_runtime_text }}", ",\"icon\":\"mdi:timer-outline\"");
      mqtt_publish_module_entity(m, "sensor", "filter_remaining", base + String(mqtt_txt(" Filter-Restlaufzeit", " Filter remaining time")), "{{ value_json.fanio_filter_remaining_text }}", ",\"icon\":\"mdi:timer-sand\"");
    }
  }

  if (m.type == MODULE_WELLER_ZERO_SMOG) {
    mqtt_publish_module_entity(m, "button", "reset_filter", base + String(mqtt_txt(" Filterbetriebszeit zurücksetzen", " Reset filter operating time")), nullptr, ",\"pl_prs\":\"RESET\",\"icon\":\"mdi:air-filter\"", mqtt_module_command_leaf(addr, "weller_reset_filter"), false);
    String filter_options = F(",\"options\":[");
    filter_options += '"'; filter_options += mqtt_txt("Aus", "Off"); filter_options += '"';
    for (uint8_t option = 0; option < 30; ++option) {
      const uint16_t minutes = option < 23 ? (option + 1U) * 60U : (option < 29 ? (option - 22U) * 1440U : 9600U);
      filter_options += ',';
      filter_options += '"'; filter_options += duration_text_minutes(minutes); filter_options += '"';
    }
    filter_options += F("],\"icon\":\"mdi:calendar-sync\"");
    mqtt_publish_module_entity(m, "select", "filter_interval", base + String(mqtt_txt(" Filter-Wechselintervall", " Filter replacement interval")), "{{ value_json.filter_lifetime_text }}", filter_options.c_str(), mqtt_module_command_leaf(addr, "weller_filter_interval"));
    mqtt_publish_module_entity(m, "binary_sensor", "weller_link", base + String(mqtt_txt(" Weller Verbindung", " Weller Link")), "{{ 'ON' if value_json.weller_link else 'OFF' }}", ",\"dev_cla\":\"connectivity\"");
    mqtt_publish_module_entity(m, "number", "speed", base + String(mqtt_txt(" Drehzahl", " Speed")), "{{ value_json.speed }}", ",\"min\":30,\"max\":100,\"step\":1,\"mode\":\"slider\",\"unit_of_meas\":\"%\",\"icon\":\"mdi:fan\"", mqtt_module_command_leaf(addr, "weller_speed"));
    mqtt_publish_module_entity(m, "switch", "fan", base + String(mqtt_txt(" Lüfter", " Fan")), "{{ 'ON' if value_json.fan else 'OFF' }}", ",\"pl_on\":\"ON\",\"pl_off\":\"OFF\",\"stat_on\":\"ON\",\"stat_off\":\"OFF\"", mqtt_module_command_leaf(addr, "weller_fan"));
    mqtt_publish_module_entity(m, "switch", "light", base + String(mqtt_txt(" Licht", " Light")), "{{ 'ON' if value_json.light else 'OFF' }}", ",\"pl_on\":\"ON\",\"pl_off\":\"OFF\",\"stat_on\":\"ON\",\"stat_off\":\"OFF\"", mqtt_module_command_leaf(addr, "weller_light"));
    mqtt_publish_module_entity(m, "sensor", "rpm", base + String(mqtt_txt(" RPM", " RPM")), "{{ value_json.rpm }}", ",\"unit_of_meas\":\"rpm\",\"stat_cla\":\"measurement\"");
    mqtt_publish_module_entity(m, "sensor", "filter", base + String(mqtt_txt(" Filterzustand", " Filter status")), "{{ value_json.filter_text }}", ",\"icon\":\"mdi:air-filter\"");
    mqtt_publish_module_entity(m, "sensor", "filter_lifetime", base + String(mqtt_txt(" Filter-Wechselintervall", " Filter replacement interval")), "{{ value_json.filter_lifetime_text }}", ",\"icon\":\"mdi:calendar-sync\"");
    mqtt_publish_module_entity(m, "sensor", "filter_runtime", base + String(mqtt_txt(" Filterbetriebszeit", " Filter operating time")), "{{ value_json.filter_runtime_text }}", ",\"icon\":\"mdi:timer-outline\"");
    mqtt_publish_module_entity(m, "sensor", "filter_remaining", base + String(mqtt_txt(" Filter-Restlaufzeit", " Filter remaining time")), "{{ value_json.filter_remaining_text }}", ",\"icon\":\"mdi:timer-sand\"");
  }

  if (m.type == MODULE_DISPLAY || (m.caps & CAP_DISPLAY)) {
    mqtt_publish_module_entity(m, "number", "brightness", base + String(mqtt_txt(" Helligkeit", " Brightness")), "{{ value_json.brightness }}", ",\"min\":10,\"max\":100,\"step\":1,\"mode\":\"slider\",\"unit_of_meas\":\"%\",\"icon\":\"mdi:brightness-6\"", mqtt_module_command_leaf(addr, "display_brightness"));
    mqtt_publish_module_entity(m, "select", "language", base + String(mqtt_txt(" Sprache", " Language")), "{{ value_json.language }}", ",\"options\":[\"English\",\"Deutsch\"],\"icon\":\"mdi:translate\"", mqtt_module_command_leaf(addr, "display_language"));
    mqtt_publish_module_entity(m, "select", "theme", base + String(mqtt_txt(" Farbschema", " Theme")), "{{ value_json.theme }}", ",\"options\":[\"Dark\",\"Light\"],\"icon\":\"mdi:theme-light-dark\"", mqtt_module_command_leaf(addr, "display_theme"));
    mqtt_publish_module_entity(m, "select", "screensaver", base + String(mqtt_txt(" Ruhemodus", " Screensaver")), "{{ value_json.screensaver }}", ",\"options\":[\"Off\",\"1 min\",\"2 min\",\"5 min\",\"10 min\"],\"icon\":\"mdi:monitor-screenshot\"", mqtt_module_command_leaf(addr, "display_screensaver"));
    if (m.display_rotation_supported)
      mqtt_publish_module_entity(m, "select", "rotation", base + String(mqtt_txt(" Ausrichtung", " Orientation")),
        "{{ value_json.rotation }}", ",\"options\":[\"0\\u00b0\",\"180\\u00b0\"],\"icon\":\"mdi:rotate-right\"",
        mqtt_module_command_leaf(addr, "display_rotation"));
    if (m.display_backlight_supported) {
      mqtt_publish_module_entity(m, "select", "backlight_mode", base + String(mqtt_txt(" Beleuchtung ausschalten", " Backlight off")), "{{ value_json.backlight_mode }}", mqtt_txt(",\"options\":[\"Aus\",\"Nur im Energiesparmodus\",\"Immer\"],\"icon\":\"mdi:lightbulb-auto-outline\"", ",\"options\":[\"Off\",\"Only in power saving\",\"Always\"],\"icon\":\"mdi:lightbulb-auto-outline\""), mqtt_module_command_leaf(addr, "display_backlight_mode"));
      String delay_options = ",\"options\":[";
      for (uint8_t minutes = 1; minutes <= 60; ++minutes) {
        if (minutes > 1) delay_options += ',';
        delay_options += '\"'; delay_options += minutes; delay_options += " min\"";
      }
      delay_options += "],\"icon\":\"mdi:timer-outline\"";
      mqtt_publish_module_entity(m, "select", "backlight_timeout", base + String(mqtt_txt(" Beleuchtung Wartezeit", " Backlight delay")), "{{ value_json.backlight_timeout }}", delay_options.c_str(), mqtt_module_command_leaf(addr, "display_backlight_timeout"));
      mqtt_publish_module_entity(m, "binary_sensor", "backlight_on", base + String(mqtt_txt(" Hintergrundbeleuchtung", " Backlight")), "{{ 'ON' if value_json.backlight_on else 'OFF' }}", ",\"icon\":\"mdi:lightbulb-outline\"");
    }
  }

  // Universal/Modbus profile changes are reconciled by the persisted manifest:
  // only entities that existed previously but are no longer desired are cleared.
  mqtt_publish_universal_descriptor_entities(m, base);
}

static void mqtt_publish_discovery() {
  if (!mqtt_ha_discovery || !mqtt_client.connected()) return;
  heap_diag_set_context(HEAP_DIAG_CTX_MQTT, "discovery");

  // Capture the exact module discovery set produced by this pass.
  // A failed retained publish must not be treated as a completed HA discovery.
  mqtt_discovery_publish_failed = false;
  mqtt_manifest_begin_capture();
  heap_diag_sample("mqtt_discovery_begin");
  mqtt_publish_discovery_entity("binary_sensor", "output", mqtt_txt("Ausgang", "Output"), "{{ \'ON\' if value_json.output else \'OFF\' }}", nullptr, nullptr, nullptr, true);
  mqtt_publish_discovery_entity("sensor", "power", mqtt_txt("Angeforderte Leistung", "Requested Power"), "{{ (value_json.power | int / 10) | round(0) }}", "%", nullptr, "measurement");
  mqtt_publish_discovery_entity("sensor", "afterrun", mqtt_txt("Nachlauf", "Afterrun"), "{{ value_json.afterrun_text }}");
  mqtt_publish_discovery_entity("sensor", "modules", mqtt_txt("Module", "Modules"), "{{ value_json.modules }}", nullptr, nullptr, "measurement");
  mqtt_publish_discovery_entity("sensor", "jbc_error", mqtt_txt("JBC Fehler", "JBC Error"), "{{ value_json.jbc_error }}", nullptr, nullptr, "measurement");
  mqtt_publish_discovery_entity("sensor", "jbc_error_text", mqtt_txt("JBC Fehlertext", "JBC Error Text"), "{{ value_json.jbc_error_text }}");
  mqtt_publish_discovery_entity("sensor", "alarm_count", mqtt_txt("Alarm Anzahl", "Alarm Count"), "{{ value_json.alarm_count }}", nullptr, nullptr, "measurement");
  mqtt_publish_discovery_entity("sensor", "alarm_text", mqtt_txt("Alarm Text", "Alarm Text"), "{{ (value_json.get('alarm_text') or (value_json.get('alarms', []) | join('; ')) or 'OK')[:255] }}");
  mqtt_publish_discovery_entity("sensor", "wifi_rssi", mqtt_txt("WLAN Signal", "WiFi RSSI"), "{{ value_json.wifi_rssi }}", "dBm", "signal_strength", "measurement");
  mqtt_publish_discovery_entity("sensor", "network_transport", mqtt_txt("Netzwerk", "Network"), mqtt_txt("{{ {'ethernet':'Ethernet','wifi':'WLAN','ap':'Access Point','offline':'Getrennt'}.get(value_json.get('network_transport')) }}", "{{ {'ethernet':'Ethernet','wifi':'WiFi','ap':'Access Point','offline':'Disconnected'}.get(value_json.get('network_transport')) }}"));
  mqtt_publish_discovery_entity("sensor", "ip", mqtt_txt("IP Adresse", "IP Address"), "{{ value_json.ip }}");
  mqtt_publish_discovery_entity("sensor", "datetime", mqtt_txt("Datum/Zeit", "Date Time"), "{{ value_json.datetime }}");
  mqtt_publish_discovery_entity("sensor", "mqtt_state", mqtt_txt("MQTT Status", "MQTT State"), "{{ value_json.mqtt_state_text }}");
  mqtt_publish_discovery_entity("sensor", "mqtt_state_code", mqtt_txt("MQTT Statuscode", "MQTT State Code"), "{{ value_json.mqtt_state }}", nullptr, nullptr, "measurement");
  mqtt_publish_discovery_entity("sensor", "heap", mqtt_txt("Freier Heap", "Free Heap"), "{{ (value_json.heap | int / 1024) | round(0) }}", "KiB", "data_size", "measurement");
  mqtt_publish_discovery_entity("sensor", "cpu", mqtt_txt("CPU Last", "CPU Load"), "{{ value_json.cpu }}", "%", nullptr, "measurement");
  mqtt_publish_discovery_entity("sensor", "firmware", "Firmware", "{{ value_json.fw }}");
  mqtt_publish_discovery_entity("sensor", "serial_number", mqtt_txt("Seriennummer", "Serial number"), "{{ value_json.uid }}");
  mqtt_publish_discovery_control("button", "restart", mqtt_txt("Neustart", "Restart"), nullptr, "cmd/restart", ",\"pl_prs\":\"RESTART\",\"ent_cat\":\"diagnostic\",\"icon\":\"mdi:restart\"");
  mqtt_publish_discovery_entity("sensor", "uptime", mqtt_txt("Laufzeit", "Uptime"), "{{ value_json.uptime_text }}");
  mqtt_publish_discovery_entity("sensor", "heap_min", mqtt_txt("Minimaler freier Heap", "Minimum free heap"), "{{ (value_json.heap_min | int / 1024) | round(0) }}", "KiB", "data_size", "measurement");
  mqtt_publish_discovery_entity("sensor", "loop_max", mqtt_txt("Maximale Loop-Zeit", "Maximum loop time"), "{{ value_json.loop_max_ms }}", "ms", nullptr, "measurement");
  mqtt_publish_discovery_entity("binary_sensor", "work", "Work", "{{ 'ON' if value_json.work_mask else 'OFF' }}", nullptr, nullptr, nullptr, true);
  mqtt_publish_discovery_entity("binary_sensor", "eco", mqtt_txt("Energiesparen", "Power saving"), "{{ 'ON' if value_json.eco_mode else 'OFF' }}", nullptr, nullptr, nullptr, true);
  mqtt_publish_discovery_entity("sensor", "feedback_rpm", mqtt_txt("Lüfter RPM", "Fan RPM"), "{{ value_json.feedback_rpm }}", "rpm", nullptr, "measurement");
  mqtt_publish_discovery_entity("sensor", "feedback_power", mqtt_txt("Ausgang Rückmeldung", "Output power feedback"), "{{ value_json.feedback_power }}", "%", nullptr, "measurement");
  mqtt_publish_discovery_entity("sensor", "output_fault", mqtt_txt("Ausgang Fehler", "Output fault"), "{{ value_json.output_fault }}");
  mqtt_publish_discovery_control("switch", "status_led_enabled", mqtt_txt("Status-LEDs", "Status LEDs"), "{{ 'ON' if value_json.status_led_enabled else 'OFF' }}", "cmd/status_led_enabled", ",\"pl_on\":\"ON\",\"pl_off\":\"OFF\",\"stat_on\":\"ON\",\"stat_off\":\"OFF\",\"icon\":\"mdi:led-on\"");
  mqtt_publish_discovery_control("number", "status_led_brightness", mqtt_txt("Status-LED Helligkeit", "Status LED brightness"), "{{ value_json.status_led_brightness }}", "cmd/status_led_brightness", ",\"min\":10,\"max\":100,\"step\":1,\"mode\":\"slider\",\"unit_of_meas\":\"%\",\"icon\":\"mdi:brightness-6\"");
  mqtt_publish_discovery_control("number", "afterrun_stand", mqtt_txt("Nachlauf Stand", "Afterrun stand"), "{{ value_json.delay_stand }}", "cmd/delay_stand", ",\"min\":0,\"max\":3600,\"step\":1,\"mode\":\"box\",\"unit_of_meas\":\"s\",\"icon\":\"mdi:timer-outline\"");
  mqtt_publish_discovery_control("number", "afterrun_work", mqtt_txt("Nachlauf Work", "Afterrun work"), "{{ value_json.delay_work }}", "cmd/delay_work", ",\"min\":0,\"max\":3600,\"step\":1,\"mode\":\"box\",\"unit_of_meas\":\"s\",\"icon\":\"mdi:timer-cog-outline\"");
  String selected_flow_extra = F(",\"min\":");
  selected_flow_extra += master_read_scheduler().activeOutputMinSelectFlow() / 10U;
  selected_flow_extra += F(",\"max\":");
  selected_flow_extra += master_read_scheduler().activeOutputMaxSelectFlow() / 10U;
  selected_flow_extra += F(",\"step\":1,\"mode\":\"slider\",\"unit_of_meas\":\"%\",\"icon\":\"mdi:fan\"");
  mqtt_publish_discovery_control("number", "selected_flow", mqtt_txt("Benutzerleistung", "Selected flow"), "{{ value_json.custom_power }}", "cmd/custom_power", selected_flow_extra.c_str());
  String afterrun_power_extra = F(",\"min\":");
  afterrun_power_extra += master_read_scheduler().activeOutputMinSelectFlow() / 10U;
  afterrun_power_extra += F(",\"max\":");
  afterrun_power_extra += master_read_scheduler().activeOutputMaxSelectFlow() / 10U;
  afterrun_power_extra += F(",\"step\":1,\"mode\":\"slider\",\"unit_of_meas\":\"%\",\"icon\":\"mdi:fan-clock\"");
  mqtt_publish_discovery_control("number", "afterrun_power", mqtt_txt("Nachlaufleistung", "Afterrun power"), "{{ value_json.afterrun_power }}", "cmd/afterrun_power", afterrun_power_extra.c_str());
  mqtt_publish_discovery_control("switch", "afterrun_power_enabled", mqtt_txt("Nachlaufleistung aktiv", "Afterrun power enabled"), "{{ 'ON' if value_json.afterrun_power_enabled else 'OFF' }}", "cmd/afterrun_power_enabled", ",\"pl_on\":\"ON\",\"pl_off\":\"OFF\",\"stat_on\":\"ON\",\"stat_off\":\"OFF\",\"icon\":\"mdi:fan-clock\"");
  mqtt_publish_discovery_control("switch", "continuous_suction", mqtt_txt("Dauerlauf", "Continuous suction"), "{{ 'ON' if value_json.continuous_set else 'OFF' }}", "cmd/continuous", ",\"pl_on\":\"ON\",\"pl_off\":\"OFF\",\"stat_on\":\"ON\",\"stat_off\":\"OFF\",\"icon\":\"mdi:fan-auto\"");
  mqtt_publish_discovery_control("switch", "stand_intakes", mqtt_txt("Stand Intakes", "Stand intakes"), "{{ 'ON' if value_json.stand_intakes else 'OFF' }}", "cmd/stand_intakes", ",\"pl_on\":\"ON\",\"pl_off\":\"OFF\",\"stat_on\":\"ON\",\"stat_off\":\"OFF\",\"icon\":\"mdi:soldering-iron\"");
  String suction_level_extra = web_is_german()
    ? F(",\"options\":[\"Hoch\",\"Mittel\",\"Niedrig\",\"Benutzer\"],\"icon\":\"mdi:fan-speed-3\"")
    : F(",\"options\":[\"High\",\"Medium\",\"Low\",\"Custom\"],\"icon\":\"mdi:fan-speed-3\"");
  mqtt_publish_discovery_control("select", "suction_level", mqtt_txt("Absaugstufe", "Suction level set"), "{{ value_json.suction_name }}", "cmd/suction_level", suction_level_extra.c_str());
  String main_input_extra = mqtt_main_input_options_extra();
  mqtt_publish_discovery_control("select", "main_input", mqtt_txt("Haupteingang", "Main input"), "{{ value_json.main_input_name }}", "cmd/main_input", main_input_extra.c_str());
  String main_output_extra = mqtt_main_output_options_extra();
  mqtt_publish_discovery_control("select", "main_output", mqtt_txt("Hauptausgang Absaugung", "Main extractor output"), "{{ value_json.main_output_name }}", "cmd/main_output", main_output_extra.c_str());
  uint8_t order[ModuleRegistry::MAX_MODULES];
  const uint8_t count = mqtt_sorted_module_indices(order, sizeof(order));
  for (uint8_t oi = 0; oi < count; ++oi) {
    const ModuleRecord& m = master_read_registry().at(order[oi]);

    // A temporary disconnect changes availability, not the entity inventory.
    mqtt_manifest_note_module(m.addr);
    mqtt_publish_module_discovery(m);
    if (!m.online) mqtt_publish_module_offline(m.addr);
  }

  if (!mqtt_discovery_publish_failed) mqtt_jbc_cleanup_schedule();
  if (mqtt_discovery_publish_failed) {
    // Do not persist/reconcile a partial desired set and do not advance the
    // discovery signature. mqtt_loop() will retry the full pass.
    mqtt_manifest_capture_active = false;
    mqtt_discovery_published = false;
    mqtt_next_discovery_check_ms = millis() - 4000UL;
    heap_diag_sample("mqtt_discovery_retry");
  } else {
    mqtt_manifest_end_capture_and_reconcile();
    mqtt_discovery_signature = mqtt_module_discovery_signature_now();
    mqtt_discovery_published = true;
    heap_diag_sample("mqtt_discovery_end");
  }
}

static bool mqtt_payload_bool(const String& value) {
  return value == "1" || value == "ON" || value == "on" || value == "true" || value == "True";
}

static void mqtt_apply_command(const String& leaf, const String& value) {
  MasterReadScope read;
  if (!read) return;
  if (leaf == "restart") {
    if (value == "RESTART" && !hosted_c6_busy() && !master_update_active && !master_read_scheduler().firmwareUpdateActive()) {
      const uint32_t due = millis() + 250UL;
      master_update_restart_due_ms.store(due ? due : 1UL);
    }
    return;
  }
  const JbcModuleState& cs = master_read_scheduler().controlSettings();
  uint8_t suction = cs.suction_level;
  uint16_t select_flow = cs.select_flow ? cs.select_flow : 1000;
  uint16_t delay_work = cs.delay_work_sec;
  uint16_t delay_stand = cs.delay_stand_sec;
  bool stand_intakes = cs.stand_intakes != 0;
  bool continuous = cs.continuous != 0;

  if (leaf == "suction_level") {
    if (value == "High" || value == "high" || value == "Hoch" || value == "hoch" || value == "0") suction = 0;
    else if (value == "Medium" || value == "medium" || value == "Mittel" || value == "mittel" || value == "1") suction = 1;
    else if (value == "Low" || value == "low" || value == "Niedrig" || value == "niedrig" || value == "2") suction = 2;
    else suction = 3;
  } else if (leaf == "custom_power") {
    uint16_t percent = (uint16_t)strtoul(value.c_str(), nullptr, 10);
    const uint16_t min_percent = master_read_scheduler().activeOutputMinSelectFlow() / 10U;
    const uint16_t max_percent = master_read_scheduler().activeOutputMaxSelectFlow() / 10U;
    if (percent < min_percent) percent = min_percent;
    if (percent > max_percent) percent = max_percent;
    select_flow = percent * 10U;
  } else if (leaf == "afterrun_power") {
    uint16_t percent = (uint16_t)strtoul(value.c_str(), nullptr, 10);
    const uint16_t min_percent = master_read_scheduler().activeOutputMinSelectFlow() / 10U;
    const uint16_t max_percent = master_read_scheduler().activeOutputMaxSelectFlow() / 10U;
    if (percent < min_percent) percent = min_percent;
    if (percent > max_percent) percent = max_percent;
    master_cmd_set_afterrun_power_profile(master_read_scheduler().afterrunPowerProfileEnabled(), percent * 10U, true);
    mqtt_last_publish_ms = 0;
    return;
  } else if (leaf == "afterrun_power_enabled") {
    master_cmd_set_afterrun_power_profile(mqtt_payload_bool(value), master_read_scheduler().afterrunPower(), true);
    mqtt_last_publish_ms = 0;
    return;
  } else if (leaf == "delay_work") {
    uint32_t v = strtoul(value.c_str(), nullptr, 10);
    if (v > 3600UL) v = 3600UL;
    delay_work = (uint16_t)v;
  } else if (leaf == "delay_stand") {
    uint32_t v = strtoul(value.c_str(), nullptr, 10);
    if (v > 3600UL) v = 3600UL;
    delay_stand = (uint16_t)v;
  } else if (leaf == "stand_intakes") {
    stand_intakes = mqtt_payload_bool(value);
  } else if (leaf == "continuous") {
    continuous = mqtt_payload_bool(value);
  } else if (leaf == "status_led_enabled") {
    save_status_led_config(mqtt_payload_bool(value), status_led_brightness_pct);
    mqtt_last_publish_ms = 0;
    return;
  } else if (leaf == "status_led_brightness") {
    uint32_t pct = strtoul(value.c_str(), nullptr, 10);
    if (pct < 10UL) pct = 10UL;
    if (pct > 100UL) pct = 100UL;
    save_status_led_config(status_led_enabled, (uint8_t)pct);
    mqtt_last_publish_ms = 0;
    return;
  } else if (leaf == "main_input") {
    uint8_t source_type = 0;
    uint8_t source_addr = 0;
    uint8_t source_bit = 0;
    if (!mqtt_find_main_input_by_label(value, source_type, source_addr, source_bit)) return;
    if (!master_cmd_set_main_input(source_type, source_addr, source_bit)) return;
    mqtt_last_publish_ms = 0;
    return;
  } else if (leaf == "main_output") {
    uint8_t addr = 0;
    if (!mqtt_find_main_output_by_label(value, addr)) return;
    master_cmd_set_preferred_output(addr);
    mqtt_last_publish_ms = 0;
    return;
  } else {
    return;
  }
  if (!apply_control_settings(suction, select_flow, delay_work, delay_stand, stand_intakes, continuous, true)) return;
  master_cmd_persist_control_settings();
  mqtt_last_publish_ms = 0;
}

static void mqtt_callback(char* topic, uint8_t* payload, unsigned int length) {
  String prefix = mqtt_topic_path("cmd/");
  String t(topic);
  if (!t.startsWith(prefix)) return;
  String leaf = t.substring(prefix.length());
  String value;
  value.reserve(length + 1);
  for (unsigned int i = 0; i < length; ++i) value += (char)payload[i];
  value.trim();
  if (mqtt_apply_module_command(leaf, value)) return;
  mqtt_apply_command(leaf, value);
}

static bool mqtt_config_ready() {
  return mqtt_enabled && mqtt_host[0] && master_network_ready();
}

static bool mqtt_configure_client() {
  // NetworkClientSecure borrows the CA pointer. Only this task mutates its
  // snapshot; changing web settings must not invalidate an active handshake.
  static String client_ca;
  mqtt_cache_connection_status(false);
  mqtt_tls_client.stop();
  if (mqtt_tls_enabled) {
    mqtt_tls_verify_enabled = false;
    if (!mqtt_copy_ca(client_ca) || !ofe_mqtt_tls::validPem(client_ca)) {
      mqtt_last_state = ofe_mqtt_tls::MissingCa;
      return false;
    }
    mqtt_tls_client.setCACert(client_ca.c_str());
    mqtt_tls_verify_enabled = true;
    mqtt_client.setClient(mqtt_tls_client);
    mqtt_client_tls_active = true;
  } else {
    mqtt_tls_verify_enabled = false;
    mqtt_client.setClient(mqtt_plain_client);
    mqtt_client_tls_active = false;
  }
  mqtt_client.setServer(mqtt_host, mqtt_port);
  mqtt_client.setCallback(mqtt_callback);
  mqtt_client.setBufferSize(16384);
  // PubSubClient uses a blocking socket during connect/publish. Keep the
  // timeout short so an unreachable broker cannot stall the system for 15 s
  // per retry. The MQTT task is separate from the web task, but this also
  // protects boot and diagnostics responsiveness.
  mqtt_client.setSocketTimeout(2);
  mqtt_client.setKeepAlive(15);
  return true;
}

static bool mqtt_connect_if_needed() {
  if (!mqtt_config_ready()) {
    mqtt_cache_connection_status(false);
    if (mqtt_client.connected()) {
      mqtt_publish_all_availability_offline();
      mqtt_client.disconnect();
    }
    mqtt_was_connected = false;
    mqtt_discovery_published = false;
    return false;
  }
  if (mqtt_client.connected()) {
    mqtt_cache_connection_status(true);
    return true;
  }
  mqtt_cache_connection_status(false);
  const uint32_t now = millis();
  if ((int32_t)(now - mqtt_next_connect_ms) < 0) return false;
  mqtt_next_connect_ms = now + 5000UL;
  heap_diag_set_context(HEAP_DIAG_CTX_MQTT, "connect");
  heap_diag_sample("mqtt_connect_begin");
  if (!mqtt_configure_client()) {
    mqtt_was_connected = false;
    mqtt_discovery_published = false;
    heap_diag_sample("mqtt_tls_config_invalid");
    heap_diag_clear_context(HEAP_DIAG_CTX_MQTT);
    return false;
  }
  const String client_id = mqtt_client_identity();
  String will_topic = mqtt_topic_path("status");
  bool ok = false;
  if (mqtt_user[0]) ok = mqtt_client.connect(client_id.c_str(), mqtt_user, mqtt_password, will_topic.c_str(), 0, true, "offline");
  else ok = mqtt_client.connect(client_id.c_str(), will_topic.c_str(), 0, true, "offline");
  mqtt_last_state = mqtt_client.state();
  mqtt_cache_connection_status(ok);
  if (ok) {
    mqtt_availability_cache.reset();
    mqtt_session_topic_root = will_topic.substring(0, will_topic.length() - 6);
    mqtt_publish_measured(will_topic.c_str(), "online", true);
    mqtt_client.subscribe(mqtt_topic_path("cmd/#").c_str());
    mqtt_was_connected = true;
    mqtt_last_publish_ms = 0;
    mqtt_publish_discovery();
  } else {
    Serial.print("MQTT connect failed state=");
    Serial.print(mqtt_last_state);
    Serial.print(" host=");
    Serial.print(mqtt_host);
    Serial.print(":");
    Serial.print(mqtt_port);
    Serial.print(" tls=");
    Serial.print(mqtt_tls_enabled ? "verified" : "off");
    Serial.print(" user=");
    Serial.println(mqtt_user[0] ? "set" : "empty");
  }
  heap_diag_sample(ok ? "mqtt_connect_ok" : "mqtt_connect_failed");
  heap_diag_clear_context(HEAP_DIAG_CTX_MQTT);
  return ok;
}


static bool mqtt_mask_bit(uint16_t mask, uint8_t bit) {
  return (mask & (uint16_t)(1U << bit)) != 0;
}

static const char* mqtt_display_language_text(uint8_t language) {
  return language == 1 ? "Deutsch" : "English";
}

static const char* mqtt_display_theme_text(uint8_t theme) {
  return theme == 1 ? "Light" : "Dark";
}

static const char* mqtt_display_screensaver_text(uint8_t minutes) {
  switch (minutes) {
    case 1: return "1 min";
    case 2: return "2 min";
    case 5: return "5 min";
    case 10: return "10 min";
    default: return "Off";
  }
}

static uint8_t mqtt_display_screensaver_value(const String& value) {
  if (value == "1 min" || value == "1") return 1;
  if (value == "2 min" || value == "2") return 2;
  if (value == "5 min" || value == "5") return 5;
  if (value == "10 min" || value == "10") return 10;
  return 0;
}

// Shared, cache-only JBC projection for MQTT and the broker-free HA API.
static void mqtt_append_jbc_usb_state(String& json, const ModuleRecord& m, bool include_controls) {
  for (uint8_t id = 0; id < HA_JBC_CONTROL_COUNT; ++id) {
    HaJbcControl control;
    if (!ha_jbc_control(m, id, web_is_german(), control)) continue;
    json += F(",\"jbc_cfg_"); json += id; json += F("\":"); json += control.valid ? control.value : -1;
  }
  if (include_controls) {
    json += F(",\"controls\":["); bool first = true;
    for (uint8_t id = 0; id < HA_JBC_CONTROL_COUNT; ++id) {
      HaJbcControl control;
      if (!ha_jbc_control(m, id, web_is_german(), control)) continue;
      if (!first) json += ','; first = false;
      json += F("{\"id\":"); json += id; json += F(",\"name\":\""); json += json_escape(control.name);
      json += F("\",\"platform\":\""); json += control.component; json += F("\",\"icon\":\""); json += control.icon;
      json += F("\",\"min\":"); json += control.minimum; json += F(",\"max\":"); json += control.maximum;
      json += F(",\"step\":"); json += control.step;
      if (control.unit) { json += F(",\"unit\":\""); json += control.unit; json += '"'; }
      json += '}';
    }
    json += ']';
  }
  const JbcUsbCoreState c = jbc_usb_core_state(m);
  json += ",\"jbc_valid\":"; json += c.valid ? "true" : "false";
  json += ",\"jbc_station_name\":\""; json += json_escape(m.jbc_usb_station_name); json += "\"";
  json += ",\"jbc_link\":"; json += c.linked ? "true" : "false";
  json += ",\"jbc_model\":\""; json += json_escape(m.jbc_usb_model); json += "\"";
  json += ",\"jbc_family\":\""; json += jbc_usb_core_family_name(c.family); json += "\"";
  json += ",\"jbc_port_count\":"; json += c.port_count;
  json += ",\"work_active\":"; json += c.work_active ? "true" : "false";
  json += ",\"stand_active\":"; json += c.stand_active ? "true" : "false";
  json += ",\"jbc_station_error\":"; if (c.station_error_valid) json += c.station_error; else json += -1;
  json += ",\"jbc_station_error_text\":\""; json += json_escape(mqtt_jbc_station_error_text(c.station_error_valid, c.station_error).c_str()); json += "\"";
  json += ",\"jbc_connect_mode\":\""; json += c.connect_mode_valid ? (c.control_mode ? "CONTROL" : "MONITOR") : "-"; json += "\"";

  for (uint8_t i = 0; i < c.port_count && i < 4; ++i) {
    const JbcUsbCorePort& port = c.ports[i];
    const String prefix = String(F("jbc_p")) + String((uint8_t)(i + 1U)) + '_';
    for (size_t index = 0; index < HA_JBC_COUNTER_COUNT; ++index) {
      const HaJbcCounterDef& def = HA_JBC_COUNTERS[index];
      if (!ha_jbc_counter_supported(m.jbc_usb_ports[i], c.family, def)) continue;
      json += ",\""; json += prefix; json += def.key; json += "\":";
      json += u64_dec(ha_jbc_counter_value(m.jbc_usb_ports[i], def));
    }
    json += ",\""; json += prefix; json += "valid\":"; json += port.valid ? "true" : "false";
    json += ",\""; json += prefix; json += "state\":\""; json += port.valid ? mqtt_jbc_state_text(port.state) : mqtt_txt("KEINE DATEN", "NO DATA"); json += "\"";
    json += ",\""; json += prefix; json += "tool\":"; if (port.valid) json += port.tool; else json += -1;
    json += ",\""; json += prefix; json += "tool_name\":\""; json += json_escape(port.valid ? mqtt_jbc_tool_name(c.family, m.jbc_usb_model, port.tool).c_str() : "-"); json += "\"";
    json += ",\""; json += prefix; json += "error\":"; if (port.valid) json += port.error; else json += -1;
    json += ",\""; json += prefix; json += "error_text\":\""; json += json_escape(mqtt_jbc_tool_error_text(c.family, port.valid, port.error).c_str()); json += "\"";
    if (c.family == JBC_USB_CORE_SOLD || c.family == JBC_USB_CORE_HA) {
      json += ",\""; json += prefix; json += "temp_c\":"; if (port.valid) json += (uint16_t)(port.actual_temp / 9U); else json += -1;
      json += ",\""; json += prefix; json += "set_temp_c\":"; if (port.selected_temp_valid) json += (uint16_t)(port.selected_temp / 9U); else json += -1;
      json += ",\""; json += prefix; json += "power_permille\":"; if (port.valid) json += port.power_permille; else json += -1;
      if (c.family == JBC_USB_CORE_SOLD) {
        json += ",\""; json += prefix; json += "future_mode\":\"";
        json += json_escape(port.valid ? mqtt_jbc_future_mode_text(port.future_mode).c_str() : "-"); json += "\"";
        json += ",\""; json += prefix; json += "transition_countdown_s\":";
        if (port.valid) json += port.transition_countdown_s; else json += -1;
      } else if (c.family == JBC_USB_CORE_HA) {
        json += ",\""; json += prefix; json += "flow_permille\":"; if (port.valid) json += port.flow_permille; else json += -1;
        json += ",\""; json += prefix; json += "set_flow_permille\":"; if (port.selected_flow_valid) json += port.selected_flow_permille; else json += -1;
        json += ",\""; json += prefix; json += "time_to_stop_ds\":"; json += port.time_to_stop;
      }
    }
  }

  if (c.family == JBC_USB_CORE_CL) {
    const JbcUsbCorePort& port = c.ports[0];
    json += ",\"jbc_cleaner_mode\":\""; json += mqtt_jbc_core_cl_mode(port.mode); json += "\"";
    json += ",\"jbc_motors\":"; json += (port.motors_valid && port.motors_on) ? "true" : "false";
    json += ",\"jbc_door_open\":"; json += (port.door_valid && port.door_open) ? "true" : "false";
  } else if (c.family == JBC_USB_CORE_PH) {
    const JbcUsbCorePort& port = c.ports[0];
    for (uint8_t tc = 0; tc < 4; ++tc) {
      json += ",\"jbc_tc"; json += (uint8_t)(tc + 1U); json += "_temp_c\":";
      if (c.ph_tc[tc].actual_valid) json += (uint16_t)(c.ph_tc[tc].actual_temp / 9U); else json += -1;
      json += ",\"jbc_tc"; json += (uint8_t)(tc + 1U); json += "_set_temp_c\":";
      if (c.ph_tc[tc].selected_valid) json += (uint16_t)(c.ph_tc[tc].selected_temp / 9U); else json += -1;
    }
    json += ",\"jbc_heater\":"; json += (port.heater_valid && port.heater_on) ? "true" : "false";
    json += ",\"jbc_heater_power_permille\":"; json += port.power_permille;
    json += ",\"jbc_selected_power_permille\":"; if (port.selected_power_valid) json += port.selected_power_permille; else json += -1;
    json += ",\"jbc_active_zones\":"; if (port.active_zones_valid) json += port.active_zones; else json += -1;
    json += ",\"jbc_work_mode\":"; json += port.mode;
    json += ",\"jbc_time_to_stop_ds\":"; json += port.time_to_stop;
  } else if (c.family == JBC_USB_CORE_FE) {
    const JbcUsbCorePort& port = c.ports[0];
    json += ",\"jbc_suction_level\":\""; json += mqtt_jbc_core_fe_level(port.mode); json += "\"";
    json += ",\"jbc_continuous\":"; json += (c.continuous_valid && c.continuous_on) ? "true" : "false";
    json += ",\"jbc_intake_work\":"; json += (port.intake_work_valid && port.intake_work_on) ? "true" : "false";
    json += ",\"jbc_intake_stand\":"; json += (port.intake_stand_valid && port.intake_stand_on) ? "true" : "false";
    json += ",\"jbc_time_to_stop_work_raw\":"; json += port.fe_time_to_stop_work;
    json += ",\"jbc_time_to_stop_stand_raw\":"; json += port.fe_time_to_stop_stand;
  } else if (c.family == JBC_USB_CORE_SF) {
    const JbcUsbCorePort& port = c.ports[0];
    json += ",\"jbc_feeding\":"; json += (port.sf_feeding_valid && port.sf_feeding) ? "true" : "false";
    json += ",\"jbc_program\":"; json += port.sf_selected_program;
    json += ",\"jbc_speed_tenth_mm_s\":"; json += port.sf_speed_tenth_mm_s;
    json += ",\"jbc_length_tenth_mm\":"; json += port.sf_length_tenth_mm;
    json += ",\"jbc_tool_enabled\":"; json += (port.sf_tool_enabled_valid && port.sf_tool_enabled) ? "true" : "false";
  }
}

static void mqtt_publish_module_state(const ModuleRecord& m) {
  mqtt_publish_module_availability(m.addr, m.online);
  MqttPerfScope prepare(MqttPerfPhase::ModuleBuild);
  // Owned by the MQTT task; clearing retains the capacity across module cycles.
  static String json;
  json.remove(0);
  if (!json.reserve(3400)) return;
  json += "{";
  json += "\"addr\":"; json += m.addr;
  json += ",\"uid\":\""; json += uid_hex(m.uid); json += "\"";
  json += ",\"online\":"; json += m.online ? "true" : "false";
  json += ",\"locate_active\":"; json += m.online && m.locate_active ? "true" : "false";
  json += ",\"connection_warnings_enabled\":"; json += m.connection_warnings_muted ? "false" : "true";
  json += ",\"telemetry_valid\":"; json += m.telemetry_valid ? "true" : "false";
  json += ",\"output_status_valid\":"; json += m.output_status_valid ? "true" : "false";
  json += ",\"universal_entities_valid\":"; json += m.universal_entities_valid ? "true" : "false";
  json += ",\"type\":"; json += m.type;
  json += ",\"type_name\":\""; json += module_type_name_for(m); json += "\"";
  json += ",\"name\":\""; json += json_escape(module_display_name(m).c_str()); json += "\"";
  json += ",\"fw\":\""; json += mqtt_fw_string(m); json += "\"";
  json += ",\"cpu\":"; json += m.module_cpu_load_pct;
  json += ",\"heap_kb\":"; json += (uint32_t)((m.module_heap_free + 512UL) / 1024UL);
  json += ",\"heap_min_kb\":"; json += (uint32_t)((m.module_heap_min + 512UL) / 1024UL);
  json += ",\"transport\":\""; json += master_display_wifi.active(m.addr) ? "wifi" : "rs485"; json += "\"";
  json += ",\"eco_mode\":"; json += m.eco_mode ? "true" : "false";
  json += ",\"uptime_s\":"; json += m.module_uptime_s;
  json += ",\"uptime_text\":\""; json += duration_text_seconds(m.module_uptime_s); json += "\"";
  json += ",\"loop_ms\":"; json += m.module_loop_max_ms;
  json += ",\"fault\":\"";
  const uint16_t combined_fault = m.io_fault_mask | m.output_fault_mask;
  json += output_fault_text_for_module(combined_fault, m.type);

  json += "\"";

  if (m.type == MODULE_JBC_BUS || (m.caps & CAP_JBC_BUS)) {
    const bool linked = m.station_addr && (m.jbc_link_flags & FAST_FLAG_CONNECTED);
    json += ",\"jbc_link\":"; json += linked ? "true" : "false";
    json += ",\"station\":\"";
    if (linked) {
      json += station_type_name(m.station_addr);
      char station_address[6];
      snprintf(station_address, sizeof(station_address), " 0x%02X", m.station_addr);
      json += station_address;
    } else json += "-";
    json += "\"";
    json += ",\"jbc_addr\":"; json += m.jbc_addr;
    json += ",\"work_active\":"; json += (linked && m.jbc_work_mask) ? "true" : "false";
    json += ",\"stand_active\":"; json += (linked && !m.jbc_work_mask) ? "true" : "false";
    json += ",\"jbc_filter_life_rx\":"; json += m.jbc_filter_life;
    json += ",\"jbc_filter_sat_rx\":"; json += m.jbc_filter_sat;
    json += ",\"jbc_stat_error_rx\":"; json += m.jbc_stat_error;
    json += ",\"work_mask\":"; json += m.jbc_work_mask;
    json += ",\"stand_mask\":"; json += m.jbc_stand_mask;
    String station_device_id = bytes_ascii(m.jbc_device_id, m.jbc_device_id_len);
    station_device_id.trim();
    json += ",\"device_id\":\""; json += json_escape(station_device_id.length() ? station_device_id.c_str() : "-"); json += "\"";
  }

  if (m.type == MODULE_JBC_USB || (m.caps & CAP_JBC_USB)) {
    mqtt_append_jbc_usb_state(json, m);
  }

  if (m.type != MODULE_WELLER_ZERO_SMOG && (m.caps & (CAP_RELAY_OUTPUT | CAP_PWM_OUTPUT | CAP_DIGITAL_OUTPUT | CAP_INPUT_KEYS))) {
    json += ",\"enabled\":"; json += m.output_enabled ? "true" : "false";
    json += ",\"main_label\":\""; json += json_escape(mqtt_alias_or(m.io_main_alias, "Relay/Fan").c_str()); json += "\"";
    json += ",\"in1_label\":\""; json += json_escape(mqtt_alias_or(m.io_in1_alias, "IN1").c_str()); json += "\"";
    json += ",\"in2_label\":\""; json += json_escape(mqtt_alias_or(m.io_in2_alias, "IN2").c_str()); json += "\"";
    json += ",\"out1_label\":\""; json += json_escape(mqtt_alias_or(m.io_out1_alias, "OUT1").c_str()); json += "\"";
    json += ",\"out2_label\":\""; json += json_escape(mqtt_alias_or(m.io_out2_alias, "OUT2").c_str()); json += "\"";
    json += ",\"power\":"; json += m.output_power;
    json += ",\"power_pct\":"; json += (uint16_t)((m.output_power + 5U) / 10U);
    json += ",\"rpm\":"; json += (m.output_rpm ? m.output_rpm : m.weller_fan_rpm);
    json += ",\"in1\":"; json += mqtt_mask_bit(m.io_input_mask, 0) ? "true" : "false";
    json += ",\"in2\":"; json += mqtt_mask_bit(m.io_input_mask, 1) ? "true" : "false";
    json += ",\"out1\":"; json += mqtt_mask_bit(m.io_output_mask, 0) ? "true" : "false";
    json += ",\"out2\":"; json += mqtt_mask_bit(m.io_output_mask, 1) ? "true" : "false";
  }

  if (mqtt_module_has_fanio_filter_telemetry(m)) {
    const uint8_t filter_mode = mqtt_fanio_filter_mode(m);
    const uint32_t filter_runtime_min = m.fanio_filter_runtime_valid ? m.fanio_filter_runtime_minutes : 0;
    const uint32_t filter_lifetime_min = m.fanio_filter_runtime_valid ? m.fanio_filter_lifetime_minutes : 0;
    const uint32_t filter_remaining_min = filter_lifetime_min > filter_runtime_min ? (filter_lifetime_min - filter_runtime_min) : 0;
    json += ",\"fanio_filter_saturation_pct\":"; json += (uint16_t)((m.fanio_filter_saturation_permille + 5U) / 10U);
    json += ",\"fanio_filter_pressure_raw\":"; json += m.fanio_filter_pressure_raw;
    json += ",\"fanio_filter_mode\":"; json += filter_mode;
    json += ",\"fanio_filter_mode_text\":\""; json += json_escape(mqtt_fanio_filter_mode_text(filter_mode)); json += "\"";
    json += ",\"fanio_filter_lifetime_min\":"; json += filter_lifetime_min;
    json += ",\"fanio_filter_lifetime_text\":\""; json += json_escape(duration_text_minutes(filter_lifetime_min).c_str()); json += "\"";
    json += ",\"fanio_filter_runtime_min\":"; json += filter_runtime_min;
    json += ",\"fanio_filter_runtime_text\":\""; json += json_escape(duration_text_minutes(filter_runtime_min).c_str()); json += "\"";
    json += ",\"fanio_filter_remaining_min\":"; json += filter_remaining_min;
    json += ",\"fanio_filter_remaining_text\":\""; json += json_escape(duration_text_minutes(filter_remaining_min).c_str()); json += "\"";
  }

  if (m.type == MODULE_WELLER_ZERO_SMOG) {
    const bool weller_link = m.weller_uart_age_sec != 0xFFFF && m.weller_uart_age_sec <= 10;
    const uint32_t filter_runtime_min = m.weller_filter_runtime_minutes;
    const uint32_t filter_lifetime_min = m.weller_programmed_filter_minutes;
    const uint32_t filter_remaining_min = filter_lifetime_min > filter_runtime_min
      ? filter_lifetime_min - filter_runtime_min
      : 0;
    json += ",\"weller_link\":"; json += weller_link ? "true" : "false";
    json += ",\"speed\":"; json += m.weller_speed_percent ? m.weller_speed_percent : 30;
    json += ",\"rpm\":"; json += m.weller_fan_rpm;
    json += ",\"fan\":"; json += mqtt_mask_bit(m.io_output_mask, 0) ? "true" : "false";
    json += ",\"light\":"; json += (mqtt_mask_bit(m.io_output_mask, 1) || m.weller_work_light) ? "true" : "false";
    json += ",\"filter_status\":"; json += m.weller_filter_status;
    json += ",\"filter_text\":\""; json += mqtt_weller_filter_text(m.weller_filter_status); json += "\"";
    json += ",\"filter_runtime_min\":"; json += filter_runtime_min;
    json += ",\"filter_runtime_text\":\""; json += duration_text_minutes(filter_runtime_min); json += "\"";
    json += ",\"filter_lifetime_min\":"; json += filter_lifetime_min;
    json += ",\"filter_lifetime_text\":\""; json += filter_lifetime_min ? duration_text_minutes(filter_lifetime_min) : String(mqtt_txt("Aus", "Off")); json += "\"";
    json += ",\"filter_remaining_min\":"; json += filter_remaining_min;
    json += ",\"filter_remaining_text\":\""; json += filter_lifetime_min ? duration_text_minutes(filter_remaining_min) : String(mqtt_txt("Aus", "Off")); json += "\"";
    // Keep the old raw state keys for user automations that consume the module
    // JSON directly. Home Assistant discovery now uses the unified names above.
    json += ",\"filter_programmed_min\":"; json += filter_lifetime_min;
    json += ",\"filter_programmed_text\":\""; json += duration_text_minutes(filter_lifetime_min); json += "\"";
    json += ",\"sw\":"; json += m.weller_version;
  }

  if (m.type == MODULE_DISPLAY || (m.caps & CAP_DISPLAY)) {
    json += ",\"brightness\":"; json += m.display_brightness_pct ? m.display_brightness_pct : 85;
    json += ",\"language\":\""; json += mqtt_display_language_text(m.display_language); json += "\"";
    json += ",\"theme\":\""; json += mqtt_display_theme_text(m.display_theme); json += "\"";
    if (m.display_rotation_supported) {
      json += ",\"rotation\":\""; json += m.display_rotation == 180 ? "180\\u00b0" : "0\\u00b0"; json += "\"";
    }
    json += ",\"screensaver\":\""; json += mqtt_display_screensaver_text(m.display_screensaver_min); json += "\"";
    if (m.display_backlight_supported) {
      json += ",\"backlight_mode\":\"";
      json += m.display_backlight_mode == 2 ? mqtt_txt("Immer", "Always") : m.display_backlight_mode == 1 ? mqtt_txt("Nur im Energiesparmodus", "Only in power saving") : mqtt_txt("Aus", "Off");
      json += "\",\"backlight_timeout\":\""; json += m.display_backlight_timeout_min; json += " min\"";
      json += ",\"backlight_on\":"; json += m.display_backlight_on ? "true" : "false";
    }
    json += ",\"view_mode\":"; json += m.display_view_mode;
  }

  if (mqtt_module_has_descriptor(m)) {
    bool emitted_entity_id[256] = {false};
    if (m.universal_descriptor_valid) {
      const char* p = m.universal_descriptor;
      while (p && *p) {
        const char* next = strchr(p, '\n');
        const size_t len = next ? (size_t)(next - p) : strlen(p);
        // Borrow descriptor spans for this publish; discovery still owns its metadata.
        ofe_entity::Definition def;
        if (ofe_entity::parse({p, len}, def) && !emitted_entity_id[def.id]) {
          emitted_entity_id[def.id] = true;
          const ofe_entity::Text access = ofe_entity::access(def);
          const bool readable = ofe_entity::equal(access, "ro") || ofe_entity::equal(access, "rw");
          const bool wo_switch_shadow = ofe_entity::equal(def.type, "switch") && ofe_entity::equal(access, "wo");
          if (readable || wo_switch_shadow) {
            json += ",\"entity_"; json += def.id; json += "\":\"";
            const UniversalEntityState* e = mqtt_universal_state_by_id(m, def.id);
            if (e) json += json_escape(mqtt_universal_entity_value_with_def(*e, def).c_str());
            else if (wo_switch_shadow) json += '0';
            json += "\"";
          }
        }
        p = next ? next + 1 : nullptr;
      }
    }
    for (uint8_t i = 0; i < m.universal_entity_count && i < ModuleRecord::UNIVERSAL_ENTITY_MAX; ++i) {
      const UniversalEntityState& e = m.universal_entities[i];
      if (emitted_entity_id[e.id]) continue;
      emitted_entity_id[e.id] = true;
      json += ",\"entity_"; json += e.id; json += "\":\"";
      json += json_escape(mqtt_universal_entity_value_for_def(m, e).c_str());
      json += "\"";
    }
  }
  json += "}";
  prepare.finish();
  mqtt_publish_measured(mqtt_module_topic(m.addr, "state").c_str(), json.c_str(), true);
}

static bool mqtt_apply_module_command(const String& leaf, const String& value) {
  MasterReadScope read;
  if (!read) return false;
  if (!leaf.startsWith("module/")) return false;
  int slash = leaf.indexOf('/', 7);
  if (slash < 0) return true;
  String addr_text = leaf.substring(7, slash);
  uint8_t addr = (uint8_t)strtoul(addr_text.c_str(), nullptr, 16);
  String action = leaf.substring(slash + 1);
  const ModuleRecord* m = master_read_registry().find(addr);
  if (!m || !m->online) return true;
  if (master_read_scheduler().moduleFirmwareUpdateActive() && master_read_scheduler().moduleFirmwareUpdateTarget() == addr) return true;
  if (action.startsWith("jbc_cfg_")) {
    char* end = nullptr;
    const unsigned long id = strtoul(action.c_str() + 8, &end, 10);
    if (end == action.c_str() + 8 || *end || id >= HA_JBC_CONTROL_COUNT) return true;
    float parsed = 0;
    HaJbcControl control;
    if (!ha_jbc_control(*m, id, false, control)) return true;
    if (!strcmp(control.component, "switch")) {
      if (value != "ON" && value != "OFF") return true; parsed = value == "ON" ? 1 : 0;
    } else if (!strcmp(control.component, "select")) {
      if (value != "Level 1" && value != "Level 2" && value != "Level 3") return true;
      parsed = value.charAt(6) - '1';
    } else {
      parsed = strtof(value.c_str(), &end); if (end == value.c_str() || *end) return true;
    }
    uint8_t payload[23], len = 0;
    if (ha_jbc_control_payload(*m, id, parsed, payload, len)) master_cmd_set_jbc_usb_config(addr, payload, len);
    return true;
  }
  if (action == "reboot") {
    if (value == "RESTART") master_cmd_module_reboot(addr);
  } else if (action == "locate" || action == "connection_warnings") {
    if (value != "ON" && value != "OFF") return true;
    if (action == "locate") {
      if (m->caps & CAP_MODULE_LOCATE) master_cmd_set_module_locate(m->uid, value == "ON");
    } else if (ofe_module_alarm::supportsConnectionWarning(*m)) {
      master_cmd_set_connection_warnings(m->uid, value == "ON");
    }
  } else if (action.startsWith("entity_")) {
    uint8_t entity_id = (uint8_t)strtoul(action.substring(7).c_str(), nullptr, 10);
    if (entity_id >= 20) {
      String out = value;
      if (out == "ON" || out == "on" || out == "true" || out == "True") out = "1";
      else if (out == "OFF" || out == "off" || out == "false" || out == "False") out = "0";
      MqttUniversalEntityDef def;
      const bool has_def = mqtt_universal_descriptor_def_for_entity(*m, entity_id, def);
      if (has_def && !mqtt_universal_entity_writable(def)) return true;
      if (has_def && mqtt_ascii_ci_eq(def.type, "select")) out = mqtt_universal_select_command_value(def, out);
      if (out.length() > MAX_PAYLOAD - 2U) return true;
      uint8_t out_len = (uint8_t)out.length();
      master_cmd_set_universal_entity(addr, entity_id, (const uint8_t*)out.c_str(), out_len);
    }
  } else if (action == "io_out1" || action == "weller_fan") {
    master_cmd_set_io_output(addr, 0x0001, mqtt_payload_bool(value) ? 0x0001 : 0);
  } else if (action == "io_out2" || action == "weller_light") {
    master_cmd_set_io_output(addr, 0x0002, mqtt_payload_bool(value) ? 0x0002 : 0);
  } else if (action == "relay_fan") {
    uint16_t power = m->output_power ? m->output_power : 100U;
    master_cmd_set_module_output(addr, mqtt_payload_bool(value), power);
  } else if (action == "output_power") {
    uint16_t percent = (uint16_t)strtoul(value.c_str(), nullptr, 10);
    if (percent > 100) percent = 100;
    master_cmd_set_module_power(addr, (uint16_t)(percent * 10U));
  } else if (action == "weller_speed") {
    uint16_t percent = (uint16_t)strtoul(value.c_str(), nullptr, 10);
    if (percent < 30) percent = 30;
    if (percent > 100) percent = 100;
    master_cmd_set_weller_speed(addr, (uint8_t)percent);
  } else if (action == "weller_reset_filter") {
    if (m->type == MODULE_WELLER_ZERO_SMOG && m->weller_uart_age_sec <= 10 && value == "RESET")
      master_cmd_reset_weller_filter(addr);
  } else if (action == "fanio_reset_filter") {
    const uint8_t mode = mqtt_fanio_filter_mode(*m);
    if (m->type == MODULE_FAN_IO_PRO && (mode == 1 || mode == 3) && value == "RESET")
      master_cmd_calibrate_fanio_filter(addr, 7, 0, 0);
  } else if (action == "weller_filter_interval") {
    if (m->type == MODULE_WELLER_ZERO_SMOG) {
      if (value == "Off" || value == "Aus") {
        master_cmd_set_weller_filter_runtime(addr, 0);
        mqtt_last_publish_ms = 0;
        return true;
      }
      for (uint8_t option = 0; option < 30; ++option) {
        const uint16_t minutes = option < 23 ? (option + 1U) * 60U : (option < 29 ? (option - 22U) * 1440U : 9600U);
        if (value == duration_text_minutes(minutes)) { master_cmd_set_weller_filter_runtime(addr, minutes); break; }
      }
    }
  } else if (action == "display_backlight_mode") {
    if (m->type != MODULE_DISPLAY || !m->display_backlight_supported) return false;
    uint8_t mode;
    if (value == "Off" || value == "Aus") mode = 0;
    else if (value == "Only in power saving" || value == "Nur im Energiesparmodus") mode = 1;
    else if (value == "Always" || value == "Immer") mode = 2;
    else return false;
    if (!master_cmd_set_display_settings(addr, 0xFF, 0xFF, 0xFF, 0xFF, mode)) return false;
  } else if (action == "display_backlight_timeout") {
    char* end = nullptr;
    const double minutes = strtod(value.c_str(), &end);
    if (end && strcmp(end, " min") == 0) end += 4;
    if (m->type != MODULE_DISPLAY || !m->display_backlight_supported ||
        !value.length() || value[0] < '0' || value[0] > '9' || !end || *end ||
        !(minutes >= 1 && minutes <= 60) || minutes != (uint8_t)minutes) return false;
    if (!master_cmd_set_display_settings(addr, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, (uint8_t)minutes)) return false;
  } else if (action == "display_brightness") {
    uint16_t brightness = (uint16_t)strtoul(value.c_str(), nullptr, 10);
    if (brightness < 10) brightness = 10;
    if (brightness > 100) brightness = 100;
    master_cmd_set_display_settings(addr, (uint8_t)brightness, m->display_language, m->display_theme, m->display_screensaver_min);
  } else if (action == "display_language") {
    uint8_t lang = (value == "Deutsch" || value == "de" || value == "1") ? 1 : 0;
    master_cmd_set_display_settings(addr, m->display_brightness_pct ? m->display_brightness_pct : 85, lang, m->display_theme, m->display_screensaver_min);
  } else if (action == "display_rotation") {
    if (m->type != MODULE_DISPLAY || !m->display_rotation_supported) return false;
    uint8_t rotation;
    if (value == "0" || value == "0\xC2\xB0") rotation = 0;
    else if (value == "180" || value == "180\xC2\xB0") rotation = 180;
    else return false;
    if (!master_cmd_set_display_settings(addr, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, rotation)) return false;
  } else if (action == "display_theme") {
    uint8_t theme = (value == "Light" || value == "light" || value == "1") ? 1 : 0;
    master_cmd_set_display_settings(addr, m->display_brightness_pct ? m->display_brightness_pct : 85, m->display_language, theme, m->display_screensaver_min);
  } else if (action == "display_screensaver") {
    master_cmd_set_display_settings(addr, m->display_brightness_pct ? m->display_brightness_pct : 85, m->display_language, m->display_theme, mqtt_display_screensaver_value(value));
  }
  mqtt_last_publish_ms = 0;
  return true;
}

static String mqtt_alarm_text_json(const String& text) {
  // HA states allow 255 characters, not bytes. Keep complete UTF-8 characters;
  // the full, unabridged alarm list remains in the alarms attribute.
  if (!text.length()) return String("OK");
  unsigned int end = 0;
  for (uint16_t characters = 0; end < text.length() && characters < 255; ++characters) {
    ++end;
    while (end < text.length() && ((uint8_t)text[end] & 0xC0U) == 0x80U) ++end;
  }
  return json_escape(text.substring(0, end).c_str());
}

static void mqtt_publish_state(bool force = false) {
  if (!mqtt_connect_if_needed()) return;
  const uint32_t now = millis();
  if (!force && (uint32_t)(now - mqtt_last_publish_ms) < MASTER_MQTT_STATE_PUBLISH_MS) return;
  mqtt_last_publish_ms = now;
  // MQTT-task-owned scratch: nested alarm/label formatting must not carry a
  // 2600-byte JSON array on the task stack. Retain its allocation across ticks.
  static constexpr size_t MQTT_STATE_PAYLOAD_BYTES = 2600;
  static OfePsramTextBuffer payload_storage;
  if (!payload_storage.reservePreferred(MQTT_STATE_PAYLOAD_BYTES - 1, MQTT_STATE_PAYLOAD_BYTES - 1)) return;
  MqttPerfScope prepare(MqttPerfPhase::MasterBuild);
  heap_diag_set_context(HEAP_DIAG_CTX_MQTT, "publish_state");
  heap_diag_sample("mqtt_state_begin");

  const JbcModuleState& js = master_read_extractor().jbcState();
  const JbcModuleState& cs = master_read_scheduler().controlSettings();
  const uint16_t system_jbc_error = master_read_scheduler().systemJbcError();
  const uint16_t custom_power = customPowerFromSelectFlow(cs.select_flow ? cs.select_flow : js.select_flow);
  const MasterAlarmJson alarms = build_master_alarm_json();
  const uint8_t alarm_count = alarms.count;
  String dt;
  time_t now_ts = time(nullptr);
  struct tm now_tm;
  if (now_ts > 1700000000 && localtime_r(&now_ts, &now_tm)) {
    char dt_buf[24];
    snprintf(dt_buf, sizeof(dt_buf), "%04d-%02d-%02d %02d:%02d:%02d", now_tm.tm_year + 1900, now_tm.tm_mon + 1, now_tm.tm_mday, now_tm.tm_hour, now_tm.tm_min, now_tm.tm_sec);
    dt = dt_buf;
  }
  String afterrun_text = duration_text_seconds((uint32_t)(master_read_extractor().afterrunLeftMs() / 1000UL));
  String main_input_name = json_escape(mqtt_main_input_label(master_read_scheduler().mainInputSourceType(), master_read_scheduler().mainInputSourceAddr(), master_read_scheduler().mainInputSourceBit()).c_str());
  String main_output_name = json_escape(mqtt_main_output_label(master_read_scheduler().preferredOutputAddr()).c_str());
  String master_ip = current_master_ip_string();
  const String master_uid = uid_hex(master_factory_uid());
  char* const payload = payload_storage.data();
  const int written = snprintf(payload, MQTT_STATE_PAYLOAD_BYTES,
           "{\"uid\":\"%s\",\"fw\":\"%s\",\"output\":%s,\"power\":%u,\"work_mask\":%u,\"afterrun_s\":%lu,\"afterrun_text\":\"%s\",\"modules\":%u,\"jbc_error\":%u,\"jbc_error_text\":\"%s\",\"alarm_count\":%u,\"alarms\":%s,\"wifi_rssi\":%d,\"ip\":\"%s\",\"datetime\":\"%s\",\"mqtt_state\":%d,\"mqtt_state_text\":\"%s\",\"heap\":%lu,\"cpu\":%u,\"status_led_enabled\":%s,\"status_led_brightness\":%u,\"main_input_name\":\"%s\",\"main_output_name\":\"%s\","
           "\"suction_level\":%u,\"suction_name\":\"%s\",\"custom_power\":%u,\"select_flow\":%u,\"afterrun_power_enabled\":%s,\"afterrun_power\":%u,\"delay_work\":%u,\"delay_stand\":%u,\"stand_intakes\":%s,\"continuous_set\":%s}",
           master_uid.c_str(),
           MASTER_FW_VERSION,
           master_read_extractor().outputEnabled() ? "true" : "false",
           (unsigned)master_read_extractor().outputPower(),
           (unsigned)js.work_mask,
           (unsigned long)master_read_extractor().afterrunLeftMs() / 1000UL,
           afterrun_text.c_str(),
           (unsigned)master_read_registry().count(),
           (unsigned)system_jbc_error,
           jbc_error_text(system_jbc_error).c_str(),
           (unsigned)alarm_count,
           alarms.strings_json.c_str(),
           WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0,
           master_ip.c_str(),
           dt.c_str(),
           mqtt_last_state,
           mqtt_state_text(mqtt_last_state),
           (unsigned long)ESP.getFreeHeap(),
           (unsigned)cpu_load_pct,
           status_led_enabled ? "true" : "false",
           (unsigned)status_led_brightness_pct,
           main_input_name.c_str(),
           main_output_name.c_str(),
           (unsigned)cs.suction_level,
           mqtt_suction_name(cs.suction_level),
           (unsigned)custom_power,
           (unsigned)cs.select_flow,
           master_read_scheduler().afterrunPowerProfileEnabled() ? "true" : "false",
           (unsigned)((master_read_scheduler().afterrunPower() + 5U) / 10U),
           (unsigned)cs.delay_work_sec,
           (unsigned)cs.delay_stand_sec,
           cs.stand_intakes ? "true" : "false",
           cs.continuous ? "true" : "false");
  if (written > 0 && (size_t)written < MQTT_STATE_PAYLOAD_BYTES) {
    const OutputModuleState& feedback = master_read_extractor().outputState();
    const ModuleRecord* output = master_read_registry().find(master_read_scheduler().outputAddr());
    String state(payload);
    state.remove(state.length() - 1);
    state += ",\"alarm_text\":\""; state += mqtt_alarm_text_json(alarms.text); state += "\"";
    state += ",\"uptime_text\":\""; state += duration_text_seconds(now / 1000UL); state += "\"";
    state += ",\"heap_min\":"; state += ESP.getMinFreeHeap();
    state += ",\"loop_max_ms\":"; state += loop_max_ms;
    state += ",\"eco_mode\":"; state += master_read_scheduler().powerSaveActive() ? "true" : "false";
    state += ",\"network_transport\":\""; state += master_network_transport_key(); state += '"';
    state += ",\"feedback_valid\":"; state += feedback.valid ? "true" : "false";
    state += ",\"feedback_rpm\":"; state += feedback.rpm;
    state += ",\"feedback_power\":"; state += (feedback.power + 5U) / 10U;
    state += ",\"output_fault\":\"";
    state += json_escape(output_fault_text_for_module(feedback.fault_mask, output ? output->type : MODULE_UNKNOWN).c_str());
    state += "\"}";
    prepare.finish();
    mqtt_publish_measured(mqtt_topic_path("state").c_str(), state.c_str(), true);
  }

  // Start a non-blocking module publish cycle. The MQTT task sends one module
  // every MASTER_MQTT_MODULE_PUBLISH_GAP_MS instead of serializing/publishing
  // all module JSON documents in this one call. This keeps MQTT state fresh
  // while removing the large periodic CPU/allocator burst.
  // A busy/large installation may need longer than one master-state interval.
  // Restarting that unfinished cycle would starve modules near its end.
  if (!mqtt_state_module_cycle_pending) {
    mqtt_state_module_count = mqtt_sorted_module_indices(
      mqtt_state_module_order, (uint8_t)sizeof(mqtt_state_module_order));
    for (uint8_t i = 0; i < mqtt_state_module_count; ++i)
      mqtt_state_module_uids[i] = master_read_registry().at(mqtt_state_module_order[i]).uid;
    mqtt_state_module_cursor = 0;
    mqtt_state_module_last_ms = 0;
    mqtt_state_module_cycle_pending = mqtt_state_module_count != 0;
  }
  heap_diag_sample("mqtt_state_end");
  heap_diag_clear_context(HEAP_DIAG_CTX_MQTT);
}

static void mqtt_publish_module_cycle_tick() {
  if (!mqtt_state_module_cycle_pending || !mqtt_client.connected()) return;
  const uint32_t now = millis();
  if (mqtt_state_module_last_ms &&
      (uint32_t)(now - mqtt_state_module_last_ms) < MASTER_MQTT_MODULE_PUBLISH_GAP_MS) return;
  mqtt_state_module_last_ms = now;

  if (mqtt_state_module_cursor >= mqtt_state_module_count) {
    mqtt_state_module_cycle_pending = false;
    return;
  }
  const uint64_t uid = mqtt_state_module_uids[mqtt_state_module_cursor++];
  const ModuleRecord* current = nullptr;
  for (uint8_t i = 0; i < master_read_registry().count(); ++i)
    if (master_read_registry().at(i).uid == uid) { current = &master_read_registry().at(i); break; }
  if (current) {
    const ModuleRecord& m = *current;
    if (m.online) mqtt_publish_module_state(m);
    else mqtt_publish_module_offline(m.addr);
  }
  if (mqtt_state_module_cursor >= mqtt_state_module_count) mqtt_state_module_cycle_pending = false;
}

static void mqtt_loop() {
  mqtt_perf_tick();
  if (mqtt_network_reconnect_requested.exchange(false)) {
    mqtt_cache_connection_status(false);
    // Socket ownership stays in the MQTT task, never in the network/HTTP task.
    if (mqtt_client.connected()) mqtt_client.disconnect();
    mqtt_was_connected=false;
    mqtt_discovery_published=false;
    mqtt_next_discovery_check_ms=0;
    mqtt_last_publish_ms=0;
    mqtt_next_connect_ms=mqtt_enabled ? millis()+250UL : 0;
  }
  if (mqtt_reconfigure_requested) {
    mqtt_cache_connection_status(false);
    if (mqtt_client.connected()) {
      mqtt_publish_all_availability_offline();
      mqtt_client.disconnect();
    }
    mqtt_reconfigure_requested = false;
    mqtt_discovery_published = false;
    mqtt_next_discovery_check_ms = 0;
    mqtt_last_publish_ms = 0;
    mqtt_next_connect_ms = mqtt_enabled ? millis() + 250UL : 0;
  }
  if (!mqtt_enabled) {
    mqtt_cache_connection_status(false);
    if (mqtt_client.connected()) {
      mqtt_publish_all_availability_offline();
      mqtt_client.disconnect();
    }
    mqtt_was_connected = false;
    mqtt_discovery_published = false;
    return;
  }
  // Also support enabling MQTT later without reserving a stack at boot when
  // MQTT is disabled. A failed allocation keeps the direct path for this boot.
  mqtt_start_publish_worker();
  const bool connected = mqtt_client.connected();
  mqtt_cache_connection_status(connected);
  if (connected) {
    mqtt_client_loop_measured();
    MasterReadScope read;
    if (!read) return;
    mqtt_cleanup_tick();
    if (mqtt_ha_discovery) {
      const uint32_t now = millis();
      if (!mqtt_discovery_published || (uint32_t)(now - mqtt_next_discovery_check_ms) >= MASTER_MQTT_DISCOVERY_CHECK_MS) {
        mqtt_next_discovery_check_ms = now;
        const String sig = mqtt_module_discovery_signature_now();
        if (!mqtt_discovery_published || sig != mqtt_discovery_signature ||
            mqtt_jbc_cleanup_needs_confirmation()) mqtt_publish_discovery();
      }
    }
    mqtt_publish_state(false);
    mqtt_publish_module_cycle_tick();
  } else {
    mqtt_connect_if_needed();
  }
}
