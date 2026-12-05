#include <Arduino.h>
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <ctime>
#include <string>
#include <vector>
struct __FlashStringHelper;
using PGM_P = const char*;
#define strlen_P strlen
#define memcpy_P memcpy
#include "OfePsramTextBuffer.h"

constexpr unsigned MASTER_MQTT_STATE_PUBLISH_MS = 350, HEAP_DIAG_CTX_MQTT = 2, MODULE_UNKNOWN = 0;
constexpr const char* MASTER_FW_VERSION = "2.1.70RC-Developer";
unsigned clockMs = 10000, mqtt_last_publish_ms = 0, builds = 0;
bool connected = true, wireless = false, contextActive = false;
unsigned millis() { return clockMs; }
bool mqtt_connect_if_needed() { return connected; }
enum class MqttPerfPhase { MasterBuild };
struct MqttPerfScope { explicit MqttPerfScope(MqttPerfPhase) {} void finish() {} };
void heap_diag_set_context(unsigned, const char*) { contextActive = true; ++builds; }
void heap_diag_sample(const char*) {}
void heap_diag_clear_context(unsigned) { contextActive = false; }
struct JbcModuleState {
  uint16_t select_flow = 400, delay_work_sec = 5, delay_stand_sec = 10;
  uint8_t suction_level = 1, work_mask = 3; bool stand_intakes = true, continuous = false;
} jbc;
struct OutputModuleState { bool valid = true; unsigned rpm = 1234, power = 400, fault_mask = 0; } feedbackFixture;
struct ModuleRecord { uint8_t type = 3; } module;
struct Extractor {
  const JbcModuleState& jbcState() const { return jbc; }
  const OutputModuleState& outputState() const { return feedbackFixture; }
  bool outputEnabled() const { return true; }
  unsigned outputPower() const { return 400; }
  unsigned afterrunLeftMs() const { return 17000; }
} extractor;
struct Scheduler {
  const JbcModuleState& controlSettings() const { return jbc; }
  uint16_t systemJbcError() const { return 0; }
  uint8_t mainInputSourceType() const { return 2; }
  uint8_t mainInputSourceAddr() const { return 32; }
  uint8_t mainInputSourceBit() const { return 1; }
  uint8_t preferredOutputAddr() const { return 32; }
  uint8_t outputAddr() const { return 32; }
  bool afterrunPowerProfileEnabled() const { return true; }
  unsigned afterrunPower() const { return 300; }
  bool powerSaveActive() const { return false; }
} scheduler;
struct ModuleRegistry {
#ifdef CONFIG_IDF_TARGET_ESP32P4
  static constexpr unsigned MAX_MODULES = 32;
#else
  static constexpr unsigned MAX_MODULES = 16;
#endif
  unsigned count() const { return 9; }
  const ModuleRecord* find(unsigned) const { return &module; }
} registry;
struct MasterAlarmJson { uint8_t count = 2; String text, strings_json; } alarmFixture;
MasterAlarmJson build_master_alarm_json() { return alarmFixture; }
uint16_t customPowerFromSelectFlow(unsigned value) { return uint16_t(value / 10); }
String duration_text_seconds(unsigned value) { return String(std::to_string(value)+"s"); }
String json_escape(const char* text) {
  std::string escaped;
  ofe_json::appendEscaped(text, [&](const char* data, size_t count) { escaped.append(data, count); return true; });
  return String(escaped);
}
String mqtt_alarm_text_json(const String& text) { return json_escape(text.c_str()); }
String inputName = "IN1", outputName = "Fan IO";
String mqtt_main_input_label(uint8_t, uint8_t, uint8_t) { return inputName; }
String mqtt_main_output_label(uint8_t) { return outputName; }
String current_master_ip_string() { return String("192.0.2.1"); }
uint64_t master_factory_uid() {
#ifdef CONFIG_IDF_TARGET_ESP32P4
  return 0x00009757D6B2F180ULL;
#else
  return 0x0000ECF7384AEC24ULL;
#endif
}
String uid_hex(uint64_t value) { char text[17]; snprintf(text, sizeof(text), "%016llX", (unsigned long long)value); return String(text); }
String jbc_error_text(unsigned) { return String("OK"); }
String output_fault_text_for_module(unsigned, uint8_t) { return String("OK"); }
constexpr unsigned WL_CONNECTED = 1;
struct Wifi { unsigned status() const { return wireless ? WL_CONNECTED : 0; } int RSSI() const { return -52; } } WiFi;
struct Esp { unsigned getFreeHeap() const { return 245760; } unsigned getMinFreeHeap() const { return 147456; } } ESP;
unsigned mqtt_last_state = 0, cpu_load_pct = 37, status_led_brightness_pct = 50, loop_max_ms = 12;
bool status_led_enabled = true;
const char* mqtt_state_text(unsigned) { return "connected"; }
const char* mqtt_suction_name(unsigned) { return "Medium"; }
const char* master_network_transport_key() { return wireless ? "wifi" : "ethernet"; }
String mqtt_topic_path(const char* leaf) { return String("ofe/serial/")+leaf; }
std::vector<std::string> messages;
bool mqtt_publish_measured(const char* topic, const char* payload, bool retained) {
  assert(!strcmp(topic, "ofe/serial/state") && retained);
  messages.emplace_back(payload); return true;
}
bool mqtt_state_module_cycle_pending = false;
uint8_t mqtt_state_module_count = 0, mqtt_state_module_cursor = 0;
uint32_t mqtt_state_module_last_ms = 0;
uint8_t mqtt_state_module_order[ModuleRegistry::MAX_MODULES]{};
uint8_t mqtt_sorted_module_indices(uint8_t* order, uint8_t capacity) {
  assert(capacity == ModuleRegistry::MAX_MODULES);
  for (uint8_t i = 0; i < 9; ++i) order[i] = i;
  return 9;
}
time_t fixture_time(time_t*) { return 1710000000; }
tm* fixture_localtime(const time_t*, tm* out) { *out = {}; out->tm_year = 126; out->tm_mon = 10; out->tm_mday = 27; return out; }
#define time fixture_time
#define localtime_r fixture_localtime
#include "master_state.inc.h"
#undef time
#undef localtime_r

void reset() { mqtt_last_publish_ms = 0; contextActive = false; mqtt_state_module_cycle_pending = false; messages.clear(); clockMs += 1000; }
int main(int argc, char** argv) {
  assert(argc == 2); const std::string mode = argv[1];
  fail_external = mode == "fallback"; fail_all = mode == "oom";
  alarmFixture.text = "Alarm \"quoted\"\\line\n"; alarmFixture.strings_json = "[\"one\",\"two\"]";
  connected = false; mqtt_publish_state(true); assert(messages.empty() && heap_calls == 0); connected = true;
  if (fail_all) {
    mqtt_publish_state(true); assert(messages.empty() && builds == 0 && !contextActive);
    assert(heap_calls == 2); fail_all = false; clockMs += 1000;
  }
  for (const bool wifi : {false, true}) for (unsigned variant = 0; variant < 3; ++variant) {
    wireless = wifi;
    inputName = variant == 0 ? String("IN1") : variant == 1 ? String("0x20 Ger\xC3\xA4t \"A\"\\B") : String(std::string(2800, 'X'));
    reset(); mqtt_publish_state_reference(true); const auto expected = messages;
    const unsigned comparisonTime = clockMs;
    reset(); clockMs = comparisonTime; mqtt_publish_state(true);
    assert(messages == expected && !contextActive);
    assert(mqtt_state_module_cycle_pending && mqtt_state_module_count == 9);
    if (variant == 2) assert(messages.empty());
    else { assert(messages.size() == 1); puts(messages[0].c_str()); }
  }
  const unsigned allocations = heap_calls;
  inputName = "IN1";
  for (unsigned i = 0; i < 200; ++i) { reset(); mqtt_publish_state(false); assert(messages.size() == 1); }
  assert(heap_calls == allocations && last_heap_bytes == 2600);
  const auto sent = messages.size(); mqtt_publish_state(false); assert(messages.size() == sent);
  mqtt_state_module_cursor = 4; mqtt_state_module_last_ms = 123;
  clockMs += 350; mqtt_publish_state(false);
  assert(mqtt_state_module_cursor == 4 && mqtt_state_module_last_ms == 123);
  printf("PASS: unchanged master-state wire bytes, PSRAM/internal reuse, OOM retry, bounds, cadence and module cycle (%s)\n", mode.c_str());
}
