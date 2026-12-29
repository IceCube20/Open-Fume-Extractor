#include <Arduino.h>
#include "src/NodeDiagnostics.h"
#include "src/NodeFaults.h"
static OfeNodeDiagnostics node_diagnostics;
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <Preferences.h>
#include <driver/gpio.h>
#include <soc/gpio_struct.h>
#include <Wire.h>
#include <stdarg.h>

#include <Update.h>
#ifndef OFE_STATUS_LED_ENABLE
#define OFE_STATUS_LED_ENABLE 1
#endif

#ifndef OFE_STATUS_LED_PIN
#define OFE_STATUS_LED_PIN 4
#endif

#include "src/Rs485PeripheralBus.h"
#include "src/OfeRs485Task.h"
#ifndef OFE_STATUS_LED_MASTER_TIMEOUT_MS
#define OFE_STATUS_LED_MASTER_TIMEOUT_MS 8000UL
#endif

#include "src/OfeStatusLed.h"
#include "src/OfeModuleEco.h"
#include "src/FanIoHardwareConfig.h"
#include "src/FanIoVirtualLeds.h"

using namespace jbc_rs485;

#ifndef RS485_RX_PIN
#define RS485_RX_PIN 26
#endif

#ifndef RS485_TX_PIN
#define RS485_TX_PIN 25
#endif

#ifndef RS485_BAUD
#define RS485_BAUD 250000 // 230400 Standart
#endif

#ifndef OUTPUT_ENABLE_PIN
#define OUTPUT_ENABLE_PIN 18
#endif

#ifndef FAN_PWM_PIN
#define FAN_PWM_PIN 19
#endif

#ifndef FAN_TACHO_PIN
#define FAN_TACHO_PIN 21
#endif

#ifndef OUTPUT_ACTIVE_HIGH
#define OUTPUT_ACTIVE_HIGH 1
#endif

#ifndef FAN_PWM_ENABLE
#define FAN_PWM_ENABLE 1
#endif

#ifndef FAN_PWM_DEFAULT_FREQUENCY_HZ
#define FAN_PWM_DEFAULT_FREQUENCY_HZ 1000U
#endif

#ifndef FAN_PWM_RESOLUTION_BITS
#define FAN_PWM_RESOLUTION_BITS 8U
#endif

#ifndef FAN_PWM_MAX_RESOLUTION_BITS
#define FAN_PWM_MAX_RESOLUTION_BITS 16U
#endif

#ifndef ESP_ARDUINO_VERSION_MAJOR
#define ESP_ARDUINO_VERSION_MAJOR 2
#endif

static const uint16_t FAN_PWM_MIN_FREQUENCY_HZ = 10U;
static const uint16_t FAN_PWM_MAX_FREQUENCY_HZ = 30000U;
#if ESP_ARDUINO_VERSION_MAJOR < 3
static const uint8_t FAN_PWM_LEDC_CHANNEL = 0;
#endif

#ifndef FAN_TACHO_ENABLE
#define FAN_TACHO_ENABLE 1
#endif

#ifndef FAN_TACHO_PULSES_PER_REV
#define FAN_TACHO_PULSES_PER_REV 2
#endif

#ifndef FAN_TACHO_STALL_TIMEOUT_MS
#define FAN_TACHO_STALL_TIMEOUT_MS 2500UL
#endif

#ifndef FAN_TACHO_FAULT_MIN_POWER
#define FAN_TACHO_FAULT_MIN_POWER 100
#endif


#ifndef OUTPUT_FAILSAFE_TIMEOUT_MS
#define OUTPUT_FAILSAFE_TIMEOUT_MS 8000UL
#endif

#ifndef GENERIC_IN1_PIN
#define GENERIC_IN1_PIN 32
#endif

#ifndef GENERIC_IN2_PIN
#define GENERIC_IN2_PIN 33
#endif

#ifndef GENERIC_OUT1_PIN
#define GENERIC_OUT1_PIN 22
#endif

#ifndef GENERIC_OUT2_PIN
#define GENERIC_OUT2_PIN 23
#endif

#ifndef GENERIC_IO_ENABLE
#define GENERIC_IO_ENABLE 1
#endif

static const uint16_t HW_VERSION = 0x0100;
#ifndef OFE_STR_HELPER
#define OFE_STR_HELPER(x) #x
#define OFE_STR(x) OFE_STR_HELPER(x)
#endif

#define OFE_MODULE_FW_MAJOR 1
#define OFE_MODULE_FW_MINOR 1
#define OFE_MODULE_FW_PATCH 85
#define OFE_MODULE_FW_SUFFIX "RC"
#define OFE_MODULE_FW_VERSION OFE_STR(OFE_MODULE_FW_MAJOR) "." OFE_STR(OFE_MODULE_FW_MINOR) "." OFE_STR(OFE_MODULE_FW_PATCH) OFE_MODULE_FW_SUFFIX

static const uint8_t FW_MAJOR = OFE_MODULE_FW_MAJOR;
static const uint8_t FW_MINOR = OFE_MODULE_FW_MINOR;
static const uint8_t FW_PATCH = OFE_MODULE_FW_PATCH;
static const char FW_SUFFIX[] = OFE_MODULE_FW_SUFFIX;
extern "C" const volatile char OFE_MODULE_FW_SIGNATURE[] __attribute__((used)) = "OFE_FW_SIG:v1;target=FAN_IO_PRO;version=" OFE_MODULE_FW_VERSION ";";
static void ofe_keep_module_fw_signature() __attribute__((noinline));
static void ofe_keep_module_fw_signature() {
  const volatile char* p = OFE_MODULE_FW_SIGNATURE;
  volatile size_t n = 0;
  while (p[n] != '\0') ++n;
  (void)n;
}
static const uint16_t FAULT_NO_TACH = 0x0100;
static const uint16_t FAULT_MASTER_TIMEOUT = 0x0200;
static const uint16_t FAULT_LOW_RPM = 0x0400;
static const uint16_t FAULT_FILTER_WARN = 0x0002;
static const uint16_t FAULT_FILTER_FULL = 0x0004;
static const uint16_t FAULT_FILTER_MISSING = 0x0008;
static const uint16_t FAULT_SENSOR = 0x0010;
static const uint8_t FILTER_FLAG_SENSOR_ENABLED = 0x01;
static const uint8_t FILTER_FLAG_SENSOR_OK = 0x02;
static const uint8_t FILTER_FLAG_ZERO_LEARNED = 0x04;
static const uint8_t FILTER_FLAG_CLEAN_LEARNED = 0x08;
static const uint8_t FILTER_FLAG_READY = 0x10;
static const uint8_t FILTER_FLAG_PRESENT = 0x20;
static const uint16_t FILTER_SENSOR_FAULT_DEBOUNCE_MS = 3000;

static HardwareSerial RS485(1);
static Link bus(RS485);
static OfeRs485Task rs485_worker;
static Preferences prefs;
static OfeStatusLed ofe_status_leds;
static bool module_eco_mode = false;
static bool module_light_sleep_armed = false;

static uint8_t module_addr = 0x20;
static char module_label[24] = {0};
static char io_alias[5][19] = {{0}};
static ofe_fanio::HardwareConfig hw_config;
static FanIoVirtualLeds virtual_leds;
// Hardware-editor transaction buffer. While a transaction is active,
// CHANNEL/FAN/FILTER writes modify only this RAM copy. The live GPIO map and
// NVS stay untouched until IO_CONFIG_COMMIT succeeds.
static ofe_fanio::HardwareConfig io_config_pending;
static uint16_t io_config_pending_pwm_frequency_hz = FAN_PWM_DEFAULT_FREQUENCY_HZ;
static bool io_config_transaction_active = false;
static uint32_t io_config_transaction_last_ms = 0;
static const uint32_t IO_CONFIG_TRANSACTION_TIMEOUT_MS = 15000UL;
static uint16_t fan_pwm_frequency_hz = FAN_PWM_DEFAULT_FREQUENCY_HZ;
static int16_t fan_pwm_attached_pin = -1;
static bool fan_pwm_ready = false;
static uint8_t fan_pwm_resolution_bits = FAN_PWM_RESOLUTION_BITS;
static char dynamic_descriptor[12288] = {0};
static bool dynamic_descriptor_dirty = true;
static bool fw_update_active = false;
static uint32_t fw_update_size = 0;
static uint32_t fw_update_last_ms = 0;
static const uint32_t FW_UPDATE_TIMEOUT_MS = 30000UL;

static void fw_update_abort_local();
static void fw_update_touch();
static void fw_update_check_timeout();
static void sample_cpu_load();
static uint64_t module_uid();
static bool valid_module_addr(uint8_t addr);
static uint16_t sanitize_output_power(uint16_t power, bool allow_zero);
static void remember_output_power(uint16_t power);
static void write_enable_pin(bool enabled);
static void apply_output();
static int16_t read_filter_pressure_raw();
static void update_filter_sensor();
static void load_filter_calibration();
static void save_filter_calibration();
static void handle_pro_calibration(const Frame& req);
static void apply_generic_outputs();
static void generic_outputs_off();
static void output_off();
static void check_output_failsafe();
static void update_rpm();
static void update_generic_inputs();
static void send_status_response(const Frame& req, Status status);
static void handle_fw_begin(const Frame& req);
static void handle_fw_chunk(const Frame& req);
static void handle_fw_end(const Frame& req);
static void handle_fw_status(const Frame& req);
static void handle_fw_abort(const Frame& req);
static void copy_label_from_payload(const Frame& req);
static void handle_set_label(const Frame& req);
static void handle_info(const Frame& req);
static void handle_caps(const Frame& req);
static void handle_status(const Frame& req);
static uint32_t discover_delay_ms(const Frame& req);
static void send_discover_response(uint8_t dst, uint8_t seq);
static void handle_discover(const Frame& req);
static void poll_pending_discover_response();
static uint32_t join_delay_ms(uint8_t round);
static void send_join_announce();
static void poll_join_announce();
static void handle_set_address_uid(const Frame& req);
static void handle_get_io(const Frame& req);
static void handle_set_io(const Frame& req);
static void handle_io_label(const Frame& req);
static void record_loop_time(uint32_t busy_us);
static void append_system_telemetry(uint8_t* payload, uint8_t& o);
static void handle_telemetry(const Frame& req);
static void handle_frame(const Frame& req);
static void poll_rs485();
void setup();
void loop();
static void fw_update_abort_local() {
  if (fw_update_active || Update.isRunning()) Update.abort();
  fw_update_active = false;
}

static void fw_update_touch() {
  fw_update_last_ms = millis();
}

static void fw_update_check_timeout() {
  if ((fw_update_active || Update.isRunning()) && (uint32_t)(millis() - fw_update_last_ms) > FW_UPDATE_TIMEOUT_MS) {
    fw_update_abort_local();
  }
}
static uint32_t fw_update_offset = 0;
#ifndef FW_UPDATE_WRITE_BUFFER_SIZE
#define FW_UPDATE_WRITE_BUFFER_SIZE 1024
#endif
static uint8_t fw_update_write_buffer[FW_UPDATE_WRITE_BUFFER_SIZE];
static size_t fw_update_write_len = 0;

static void fw_update_buffer_reset() {
  fw_update_write_len = 0;
}

static bool fw_update_buffer_flush() {
  if (!fw_update_write_len) return true;
  const size_t n = fw_update_write_len;
  if (Update.write(fw_update_write_buffer, n) != n) return false;
  fw_update_write_len = 0;
  return true;
}

static bool fw_update_buffer_append(const uint8_t* data, size_t len) {
  if (!data && len) return false;
  size_t pos = 0;
  while (pos < len) {
    const size_t free_len = FW_UPDATE_WRITE_BUFFER_SIZE - fw_update_write_len;
    if (!free_len) {
      if (!fw_update_buffer_flush()) return false;
      continue;
    }
    const size_t n = free_len < (len - pos) ? free_len : (len - pos);
    memcpy(fw_update_write_buffer + fw_update_write_len, data + pos, n);
    fw_update_write_len += n;
    pos += n;
  }
  return true;
}
static const uint16_t DEFAULT_OUTPUT_POWER = 100;
static bool output_enabled = false;
static uint16_t output_power = DEFAULT_OUTPUT_POWER;
static uint16_t manual_output_power = DEFAULT_OUTPUT_POWER;
static bool manual_output_power_dirty = false;
static uint32_t manual_output_power_save_due_ms = 0;
static uint16_t fan_rpm = 0;
static uint16_t fault_mask = 0;
// Keep pressure-sensor and runtime filter faults separate. Both sources use
// the same public FAULT_FILTER_WARN/FULL bits, so writing those bits directly
// from two independent update paths can temporarily erase the other source.
static uint16_t filter_pressure_fault_mask = 0;
static uint16_t filter_runtime_fault_mask = 0;
static volatile uint32_t tacho_edges = 0;
static uint32_t last_rpm_ms = 0;
static uint32_t last_tacho_edges = 0;
static uint32_t fan_demand_since_ms = 0;
static bool fan_demand_active = false;
static uint32_t last_master_ms = 0;
static uint16_t io_input_mask = 0;
static uint16_t io_input_raw_mask = 0;
static uint16_t io_input_event_mask = 0;
static uint32_t io_input_change_ms[ofe_fanio::MAX_INPUTS] = {};
static const uint32_t GENERIC_INPUT_DEBOUNCE_MS = 10UL;
static uint16_t io_output_mask = 0;
static uint8_t join_announce_left = 0;
static uint32_t next_join_announce_ms = 0;
static bool discover_response_pending = false;
static uint8_t discover_response_dst = ADDR_MASTER;
static uint8_t discover_response_seq = 0;
static uint32_t discover_response_due_ms = 0;
static uint32_t loop_window_ms = 0;
static uint32_t loop_max_us = 0;
static uint8_t cpu_load_pct = 0;
static uint16_t loop_max_ms = 0;
static TaskStatus_t cpu_task_stats[48];
static configRUN_TIME_COUNTER_TYPE cpu_prev_total = 0;
static configRUN_TIME_COUNTER_TYPE cpu_prev_idle = 0;
static bool cpu_runtime_valid = false;

static int16_t filter_zero_raw = 0;
static int16_t filter_clean_raw = 0;
static int16_t filter_warn_raw = 350;
static int16_t filter_full_raw = 500;
static int16_t filter_pressure_raw = 0;
static uint16_t filter_saturation_permille = 0;
static bool filter_present = true;
static bool filter_sensor_enabled = false;
static bool pressure_sensor_ok = false;
static uint32_t pressure_sensor_fault_since_ms = 0;
static uint32_t last_filter_sample_ms = 0;
static uint32_t filter_runtime_minutes = 0;
static uint32_t filter_runtime_ms_remainder = 0;
static uint32_t filter_runtime_last_ms = 0;
static uint32_t filter_runtime_save_due_ms = 0;
static bool filter_runtime_dirty = false;
static bool pressure_i2c_started = false;

static void sample_cpu_load() {
  configRUN_TIME_COUNTER_TYPE total_runtime = 0;
  const UBaseType_t task_count = uxTaskGetSystemState(
    cpu_task_stats, sizeof(cpu_task_stats) / sizeof(cpu_task_stats[0]), &total_runtime);
  if (!task_count) return;

  configRUN_TIME_COUNTER_TYPE idle_runtime = 0;
  for (UBaseType_t i = 0; i < task_count; ++i) {
    const char* name = cpu_task_stats[i].pcTaskName;
    if (name && strncmp(name, "IDLE", 4) == 0) idle_runtime += cpu_task_stats[i].ulRunTimeCounter;
  }

  if (cpu_runtime_valid) {
    const configRUN_TIME_COUNTER_TYPE elapsed = total_runtime - cpu_prev_total;
    const uint64_t capacity = (uint64_t)elapsed * configNUMBER_OF_CORES;
    uint64_t idle_delta = (configRUN_TIME_COUNTER_TYPE)(idle_runtime - cpu_prev_idle);
    if (idle_delta > capacity) idle_delta = capacity;
    if (capacity) cpu_load_pct = (uint8_t)(((capacity - idle_delta) * 100ULL + capacity / 2ULL) / capacity);
  }
  cpu_prev_total = total_runtime;
  cpu_prev_idle = idle_runtime;
  cpu_runtime_valid = true;
}

static uint64_t module_uid() {
  return 0x2000000000000000ULL | (esp_uid64() & 0x0FFFFFFFFFFFFFFFULL);
}
static bool valid_module_addr(uint8_t addr) {
  return addr >= 0x20 && addr <= 0x2F;
}

static uint16_t sanitize_output_power(uint16_t power, bool allow_zero) {
  if (allow_zero && power == 0) return 0;
  if (power > 1000) power = 1000;
  if (power < 10) power = 10;
  return power;
}

static bool fan_uses_relay() {
  return ofe_fanio::fanUsesRelay(hw_config);
}

static bool fan_uses_pwm() {
  return ofe_fanio::fanUsesPwm(hw_config);
}

static uint16_t clamp_output_power_to_config(uint16_t power) {
  if (!fan_uses_pwm()) return 1000U;
  power = sanitize_output_power(power, false);
  const uint16_t min_power = (uint16_t)hw_config.fan_min_power_percent * 10U;
  const uint16_t max_power = (uint16_t)hw_config.fan_max_power_percent * 10U;
  if (power < min_power) power = min_power;
  if (power > max_power) power = max_power;
  return power;
}

static void remember_output_power(uint16_t power) {
  power = sanitize_output_power(power, false);
  if (manual_output_power == power) return;
  manual_output_power = power;
  manual_output_power_dirty = true;
  manual_output_power_save_due_ms = millis() + 30000UL;
}

static void poll_output_power_save() {
  if (!manual_output_power_dirty) return;
  if ((int32_t)(millis() - manual_output_power_save_due_ms) < 0) return;
  if (prefs.putUShort("power", manual_output_power) == sizeof(manual_output_power)) {
    manual_output_power_dirty = false;
  } else {
    manual_output_power_save_due_ms = millis() + 60000UL;
  }
}

static bool fan_pwm_frequency_valid(uint32_t hz) {
  return hz >= FAN_PWM_MIN_FREQUENCY_HZ && hz <= FAN_PWM_MAX_FREQUENCY_HZ;
}

static void fan_pwm_set_open_drain(uint8_t pin, bool enabled) {
  // Do not call gpio_set_direction()/pinMode() after LEDC has been attached.
  // Those GPIO helpers switch the pin back to the plain GPIO function on some
  // ESP32 Arduino/IDF versions and thereby disconnect the LEDC matrix output.
  // Open-drain itself is only the PAD_DRIVER bit, so change exactly that bit
  // while leaving the peripheral routing untouched.
  if (pin <= 39U) GPIO.pin[pin].pad_driver = enabled ? 1U : 0U;
}

static void fan_pwm_detach() {
  if (fan_pwm_attached_pin < 0) {
    fan_pwm_ready = false;
    return;
  }
  const uint8_t pin = (uint8_t)fan_pwm_attached_pin;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcDetach(pin);
#else
  ledcDetachPin(pin);
#endif
  // LEDC is detached now, so returning the pin to ordinary push-pull GPIO is
  // safe and avoids leaving an old open-drain setting behind.
  fan_pwm_set_open_drain(pin, false);
  pinMode(pin, OUTPUT);
  fan_pwm_attached_pin = -1;
  fan_pwm_ready = false;
}

static bool fan_pwm_attach(uint8_t pin) {
  fan_pwm_detach();
  if (pin == ofe_fanio::PIN_UNUSED) return false;
  if (!fan_pwm_frequency_valid(fan_pwm_frequency_hz)) fan_pwm_frequency_hz = FAN_PWM_DEFAULT_FREQUENCY_HZ;
  pinMode(pin, OUTPUT);

  // The LEDC timer cannot cover 10 Hz .. 30 kHz with one fixed resolution on
  // every ESP32 target. Try the highest useful resolution first and fall back
  // until the requested frequency is representable. This keeps low frequencies
  // such as 10 Hz valid while preserving good duty resolution at higher rates.
  fan_pwm_ready = false;
  fan_pwm_resolution_bits = FAN_PWM_RESOLUTION_BITS;
  for (int bits = (int)FAN_PWM_MAX_RESOLUTION_BITS; bits >= (int)FAN_PWM_RESOLUTION_BITS; --bits) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    if (ledcAttach(pin, fan_pwm_frequency_hz, (uint8_t)bits)) {
      fan_pwm_ready = true;
      fan_pwm_resolution_bits = (uint8_t)bits;
      break;
    }
#else
    const double actual = ledcSetup(FAN_PWM_LEDC_CHANNEL, fan_pwm_frequency_hz, (uint8_t)bits);
    if (actual > 0.0) {
      ledcAttachPin(pin, FAN_PWM_LEDC_CHANNEL);
      fan_pwm_ready = true;
      fan_pwm_resolution_bits = (uint8_t)bits;
      break;
    }
#endif
  }
  fan_pwm_attached_pin = fan_pwm_ready ? (int16_t)pin : -1;
  if (fan_pwm_ready) {
    // Set only the open-drain pad flag AFTER LEDC routing exists. Changing the
    // whole GPIO direction here would break PWM output on affected cores.
    fan_pwm_set_open_drain(pin, (hw_config.fan_pwm_flags & ofe_fanio::FAN_PWM_OPEN_DRAIN) != 0);
  }
  return fan_pwm_ready;
}

static void fan_pwm_write(uint8_t duty) {
  if (!fan_pwm_ready || fan_pwm_attached_pin < 0) return;
  const uint32_t max_duty = (1UL << fan_pwm_resolution_bits) - 1UL;
  const uint32_t scaled_duty = ((uint32_t)duty * max_duty + 127UL) / 255UL;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite((uint8_t)fan_pwm_attached_pin, scaled_duty);
#else
  ledcWrite(FAN_PWM_LEDC_CHANNEL, scaled_duty);
#endif
}


static void IRAM_ATTR tacho_isr() {
  ++tacho_edges;
}

static void write_enable_pin(bool enabled) {
  if (!(hw_config.fan_flags & ofe_fanio::CHANNEL_ENABLED) || !fan_uses_relay() || hw_config.fan_enable_pin == ofe_fanio::PIN_UNUSED) return;
  const bool active_low = (hw_config.fan_enable_flags & ofe_fanio::FAN_ENABLE_ACTIVE_LOW) != 0;
  digitalWrite(hw_config.fan_enable_pin, (enabled != active_low) ? HIGH : LOW);
}

static void apply_output() {
  const bool configured = (hw_config.fan_flags & ofe_fanio::CHANNEL_ENABLED) != 0;
  const uint16_t effective_power = clamp_output_power_to_config(output_power);
  const bool demand = configured && output_enabled && (!fan_uses_pwm() || effective_power >= FAN_TACHO_FAULT_MIN_POWER);
  if (demand && !fan_demand_active) {
    fan_demand_since_ms = millis();
    fault_mask &= (uint16_t)~(FAULT_NO_TACH | FAULT_LOW_RPM);
  } else if (!demand) {
    fan_demand_since_ms = 0;
    fault_mask &= (uint16_t)~(FAULT_NO_TACH | FAULT_LOW_RPM);
  }
  fan_demand_active = demand;

  write_enable_pin(configured && output_enabled);
  if (fan_uses_pwm() && hw_config.fan_pwm_pin != ofe_fanio::PIN_UNUSED) {
    int duty = configured && output_enabled ? map(effective_power, 0, 1000, 0, 255) : 0;
    if (hw_config.fan_pwm_flags & ofe_fanio::FAN_PWM_ACTIVE_LOW) duty = 255 - duty;
    fan_pwm_write((uint8_t)constrain(duty, 0, 255));
  }
}

static uint8_t pressure_crc8(const uint8_t* data, uint8_t len) {
  uint8_t crc = 0xFF;
  for (uint8_t i = 0; i < len; ++i) {
    crc ^= data[i];
    for (uint8_t bit = 0; bit < 8; ++bit) crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
  }
  return crc;
}

static void pressure_sensor_begin() {
  pressure_i2c_started = false;
  if (hw_config.pressure_type != ofe_fanio::PRESSURE_SDP3X) return;
  if (!Wire.begin(hw_config.pressure_pin_a, hw_config.pressure_pin_b, 100000)) return;
  Wire.beginTransmission(hw_config.pressure_i2c_address);
  Wire.write(0x36);
  Wire.write(0x08);
  pressure_i2c_started = Wire.endTransmission() == 0;
}

static int16_t read_filter_pressure_raw() {
  pressure_sensor_ok = false;
  if (hw_config.pressure_type == ofe_fanio::PRESSURE_ANALOG && hw_config.pressure_pin_a != ofe_fanio::PIN_UNUSED) {
    const int raw = analogRead(hw_config.pressure_pin_a);
    pressure_sensor_ok = raw >= 0;
    return (int16_t)constrain(raw, 0, 32767);
  }
  if (hw_config.pressure_type == ofe_fanio::PRESSURE_SDP3X && pressure_i2c_started) {
    const uint8_t got = Wire.requestFrom((int)hw_config.pressure_i2c_address, 9);
    if (got == 9) {
      uint8_t data[9];
      for (uint8_t i = 0; i < 9; ++i) data[i] = Wire.read();
      if (pressure_crc8(data, 2) == data[2]) {
        pressure_sensor_ok = true;
        return (int16_t)((uint16_t)data[0] << 8 | data[1]);
      }
    }
  }
  return 0;
}

static uint8_t filter_calibration_quality() {
  if (!filter_sensor_enabled) return 0;
  if (filter_clean_raw <= 0) return 1;
  if (filter_warn_raw <= filter_clean_raw) return 1;
  if (filter_full_raw <= filter_warn_raw) return 1;
  return 2;
}

static uint8_t filter_status_flags() {
  uint8_t flags = 0;
  if (filter_sensor_enabled) flags |= FILTER_FLAG_SENSOR_ENABLED;
  if (pressure_sensor_ok) flags |= FILTER_FLAG_SENSOR_OK;
  if (filter_zero_raw != 0 || filter_clean_raw != 0) flags |= FILTER_FLAG_ZERO_LEARNED;
  if (filter_clean_raw > 0) flags |= FILTER_FLAG_CLEAN_LEARNED;
  if (filter_calibration_quality() >= 2) flags |= FILTER_FLAG_READY;
  if (filter_present) flags |= FILTER_FLAG_PRESENT;
  return flags;
}

static const uint16_t FILTER_FAULT_BITS =
  FAULT_FILTER_WARN | FAULT_FILTER_FULL | FAULT_FILTER_MISSING | FAULT_SENSOR;

static void apply_filter_fault_sources() {
  fault_mask = (uint16_t)((fault_mask & (uint16_t)~FILTER_FAULT_BITS) |
                          filter_pressure_fault_mask |
                          filter_runtime_fault_mask);
}

static void clear_filter_faults() {
  filter_pressure_fault_mask = 0;
  filter_runtime_fault_mask = 0;
  apply_filter_fault_sources();
}

static void update_filter_sensor() {
  const bool use_pressure = hw_config.filter_mode == ofe_fanio::FILTER_PRESSURE || hw_config.filter_mode == ofe_fanio::FILTER_BOTH;
  filter_sensor_enabled = use_pressure && hw_config.pressure_type != ofe_fanio::PRESSURE_NONE;
  if (!filter_sensor_enabled) {
    pressure_sensor_ok = false;
    pressure_sensor_fault_since_ms = 0;
    filter_pressure_raw = 0;
    filter_saturation_permille = 0;
    // Only clear the pressure source. A runtime warning/full condition may be
    // active at the same time and must remain visible to the master/EVT LED.
    filter_pressure_fault_mask = 0;
    apply_filter_fault_sources();
    return;
  }

  filter_pressure_raw = read_filter_pressure_raw();
  if (!filter_present) filter_pressure_fault_mask |= FAULT_FILTER_MISSING;
  else filter_pressure_fault_mask &= (uint16_t)~FAULT_FILTER_MISSING;

  if (!pressure_sensor_ok) {
    if (!pressure_sensor_fault_since_ms) pressure_sensor_fault_since_ms = millis();
    if ((uint32_t)(millis() - pressure_sensor_fault_since_ms) >= FILTER_SENSOR_FAULT_DEBOUNCE_MS) {
      filter_pressure_fault_mask |= FAULT_SENSOR;
    }
    filter_pressure_fault_mask &= (uint16_t)~(FAULT_FILTER_WARN | FAULT_FILTER_FULL);
    filter_saturation_permille = 0;
    apply_filter_fault_sources();
    return;
  }

  pressure_sensor_fault_since_ms = 0;
  filter_pressure_fault_mask &= (uint16_t)~FAULT_SENSOR;
  int32_t delta = (int32_t)filter_pressure_raw - filter_zero_raw;
  if (delta < 0) delta = 0;
  int32_t span = (int32_t)filter_full_raw - filter_clean_raw;
  if (span < 1) span = 1;
  int32_t sat = ((delta - filter_clean_raw) * 1000L) / span;
  if (sat < 0) sat = 0;
  if (sat > 1000) sat = 1000;
  filter_saturation_permille = (uint16_t)sat;
  if (filter_calibration_quality() < 2) {
    filter_pressure_fault_mask &= (uint16_t)~(FAULT_FILTER_WARN | FAULT_FILTER_FULL);
    apply_filter_fault_sources();
    return;
  }
  if (delta >= filter_full_raw) filter_pressure_fault_mask |= FAULT_FILTER_FULL;
  else filter_pressure_fault_mask &= (uint16_t)~FAULT_FILTER_FULL;
  if (delta >= filter_warn_raw) filter_pressure_fault_mask |= FAULT_FILTER_WARN;
  else filter_pressure_fault_mask &= (uint16_t)~FAULT_FILTER_WARN;
  apply_filter_fault_sources();
}

static void update_filter_runtime() {
  const uint32_t now = millis();
  if (!filter_runtime_last_ms) filter_runtime_last_ms = now;
  const uint32_t elapsed = (uint32_t)(now - filter_runtime_last_ms);
  filter_runtime_last_ms = now;
  const bool use_runtime = hw_config.filter_mode == ofe_fanio::FILTER_RUNTIME || hw_config.filter_mode == ofe_fanio::FILTER_BOTH;
  if (use_runtime && output_enabled) {
    filter_runtime_ms_remainder += elapsed;
    while (filter_runtime_ms_remainder >= 60000UL) {
      filter_runtime_ms_remainder -= 60000UL;
      ++filter_runtime_minutes;
      filter_runtime_dirty = true;
      if (!filter_runtime_save_due_ms) filter_runtime_save_due_ms = now + 900000UL;
    }
  }
  if (filter_runtime_dirty && filter_runtime_save_due_ms && (int32_t)(now - filter_runtime_save_due_ms) >= 0) {
    if (prefs.putULong("f_runtime", filter_runtime_minutes) == sizeof(uint32_t)) {
      filter_runtime_dirty = false;
      filter_runtime_save_due_ms = 0;
    } else {
      // Keep the dirty flag and retry later instead of pretending the runtime
      // checkpoint reached flash.
      filter_runtime_save_due_ms = now + 60000UL;
    }
  }
  if (!use_runtime) {
    filter_runtime_fault_mask = 0;
    apply_filter_fault_sources();
    return;
  }

  const uint32_t lifetime = hw_config.filter_lifetime_minutes;
  // Evaluate the lifetime with the already tracked sub-minute remainder. This
  // keeps short test lifetimes useful: at 1 minute the 10% warning starts at
  // about 54 seconds instead of being active for the whole minute.
  const uint64_t lifetime_ms = (uint64_t)lifetime * 60000ULL;
  const uint64_t runtime_ms = (uint64_t)filter_runtime_minutes * 60000ULL +
                              (uint64_t)filter_runtime_ms_remainder;
  if (runtime_ms >= lifetime_ms) {
    filter_runtime_fault_mask = FAULT_FILTER_FULL | FAULT_FILTER_WARN;
  } else {
    const uint64_t remaining_ms = lifetime_ms - runtime_ms;
    uint64_t warn_window_ms = lifetime_ms / 10ULL;
    const uint64_t max_warn_window_ms = 1440ULL * 60000ULL;  // 24 hours
    if (warn_window_ms > max_warn_window_ms) warn_window_ms = max_warn_window_ms;
    filter_runtime_fault_mask = remaining_ms <= warn_window_ms ? FAULT_FILTER_WARN : 0;
  }
  apply_filter_fault_sources();
}

static bool flush_filter_runtime() {
  if (!filter_runtime_dirty) return true;
  if (prefs.putULong("f_runtime", filter_runtime_minutes) != sizeof(uint32_t)) return false;
  filter_runtime_dirty = false;
  filter_runtime_save_due_ms = 0;
  return true;
}

static void set_fan_output_enabled(bool enabled) {
  if (output_enabled == enabled) return;
  // Account for the time up to the OFF edge before changing the enable flag.
  update_filter_runtime();
  if (output_enabled && !enabled) flush_filter_runtime();
  output_enabled = enabled;
}

static void apply_generic_outputs() {
  for (uint8_t i = 0; i < ofe_fanio::MAX_OUTPUTS; ++i) {
    const ofe_fanio::ChannelConfig& ch = hw_config.outputs[i];
    if (!(ch.flags & ofe_fanio::CHANNEL_ENABLED) || ch.pin == ofe_fanio::PIN_UNUSED) continue;
    bool level = (io_output_mask & (uint16_t)(1U << i)) != 0;
    if (ch.flags & ofe_fanio::CHANNEL_ACTIVE_LOW) level = !level;
    digitalWrite(ch.pin, level ? HIGH : LOW);
  }
}

static void generic_outputs_off() {
  if (!io_output_mask) return;
  io_output_mask = 0;
  apply_generic_outputs();
}

static void output_off() {
  if (!output_enabled && !io_output_mask) return;
  if (output_enabled) set_fan_output_enabled(false);
  apply_output();
  generic_outputs_off();
}

static void check_output_failsafe() {
  if (!last_master_ms || (!output_enabled && !io_output_mask)) return;
  if ((uint32_t)(millis() - last_master_ms) <= OUTPUT_FAILSAFE_TIMEOUT_MS) return;
  fault_mask |= FAULT_MASTER_TIMEOUT;
  output_off();
}

static void update_rpm() {
  if (hw_config.fan_tacho_pin == ofe_fanio::PIN_UNUSED) {
    fan_rpm = 0;
    fault_mask &= (uint16_t)~(FAULT_NO_TACH | FAULT_LOW_RPM);
    return;
  }
  const uint32_t now = millis();
  if ((uint32_t)(now - last_rpm_ms) < 1000UL) return;
  const uint32_t edges = tacho_edges;
  const uint32_t delta = edges - last_tacho_edges;
  last_tacho_edges = edges;
  last_rpm_ms = now;

  uint32_t rpm = 0;
  if (hw_config.tacho_pulses_per_rev > 0) {
    rpm = (delta * 60UL) / hw_config.tacho_pulses_per_rev;
  }
  if (rpm > 65535UL) rpm = 65535UL;
  fan_rpm = (uint16_t)rpm;

  if (!fan_demand_active) {
    fault_mask &= (uint16_t)~(FAULT_NO_TACH | FAULT_LOW_RPM);
  } else if (fan_rpm > 0) {
    fault_mask &= (uint16_t)~FAULT_NO_TACH;
    if (hw_config.fan_min_rpm > 0 && fan_demand_since_ms &&
        (uint32_t)(now - fan_demand_since_ms) >= FAN_TACHO_STALL_TIMEOUT_MS && fan_rpm < hw_config.fan_min_rpm) {
      fault_mask |= FAULT_LOW_RPM;
    } else {
      fault_mask &= (uint16_t)~FAULT_LOW_RPM;
    }
  } else if (fan_demand_since_ms && (uint32_t)(now - fan_demand_since_ms) >= FAN_TACHO_STALL_TIMEOUT_MS) {
    fault_mask |= FAULT_NO_TACH;
    fault_mask &= (uint16_t)~FAULT_LOW_RPM;
  }
}

static bool generic_input_active(const ofe_fanio::ChannelConfig& ch) {
  bool active = digitalRead(ch.pin) == HIGH;
  if (ch.flags & ofe_fanio::CHANNEL_ACTIVE_LOW) active = !active;
  return active;
}

static void reset_generic_input_state() {
  const uint32_t now = millis();
  uint16_t initial = 0;
  for (uint8_t i = 0; i < ofe_fanio::MAX_INPUTS; ++i) {
    const ofe_fanio::ChannelConfig& ch = hw_config.inputs[i];
    io_input_change_ms[i] = now;
    if (!(ch.flags & ofe_fanio::CHANNEL_ENABLED) || ch.pin == ofe_fanio::PIN_UNUSED) continue;
    if (generic_input_active(ch)) initial |= (uint16_t)(1U << i);
  }
  io_input_raw_mask = initial;
  io_input_mask = initial;
  io_input_event_mask = 0;
}

static void update_generic_inputs() {
  const uint32_t now = millis();
  uint16_t enabled_mask = 0;
  for (uint8_t i = 0; i < ofe_fanio::MAX_INPUTS; ++i) {
    const ofe_fanio::ChannelConfig& ch = hw_config.inputs[i];
    const uint16_t bit = (uint16_t)(1U << i);
    if (!(ch.flags & ofe_fanio::CHANNEL_ENABLED) || ch.pin == ofe_fanio::PIN_UNUSED) {
      io_input_raw_mask &= (uint16_t)~bit;
      io_input_mask &= (uint16_t)~bit;
      io_input_event_mask &= (uint16_t)~bit;
      continue;
    }
    enabled_mask |= bit;
    const bool raw_active = generic_input_active(ch);
    const bool previous_raw = (io_input_raw_mask & bit) != 0;
    if (raw_active != previous_raw) {
      if (raw_active) io_input_raw_mask |= bit;
      else io_input_raw_mask &= (uint16_t)~bit;
      io_input_change_ms[i] = now;
    }

    const bool stable_active = (io_input_mask & bit) != 0;
    if (raw_active != stable_active &&
        (uint32_t)(now - io_input_change_ms[i]) >= GENERIC_INPUT_DEBOUNCE_MS) {
      if (raw_active) {
        io_input_mask |= bit;
        // Rising/activation events are held until a master live poll fetches
        // them. This makes short button presses reliable even when they start
        // and end completely between two RS485 status polls.
        io_input_event_mask |= bit;
      } else {
        io_input_mask &= (uint16_t)~bit;
      }
    }
  }
  io_input_raw_mask &= enabled_mask;
  io_input_mask &= enabled_mask;
  io_input_event_mask &= enabled_mask;
}

static void send_status_response(const Frame& req, Status status) {
  Frame resp;
  resp.dst = req.src;
  resp.src = module_addr;
  resp.seq = req.seq;
  resp.cmd = req.cmd | 0x80;
  resp.len = 1;
  resp.payload[0] = status;
  bus.send(resp);
}

static void handle_fw_begin(const Frame& req) {
  if (req.len < 4) {
    send_status_response(req, STATUS_BAD_LEN);
    return;
  }
  output_off();
  const uint32_t size = get_u32_le(req.payload);
  if (fw_update_active && fw_update_offset == 0 && fw_update_size == size) {
    fw_update_touch();
    send_status_response(req, STATUS_OK);
    return;
  }
  // A restart after data requires an explicit abort; retain the owned session.
  if (fw_update_active || Update.isRunning()) {
    send_status_response(req, STATUS_BUSY);
    return;
  }
  if (!Update.begin(size ? size : UPDATE_SIZE_UNKNOWN)) {
    send_status_response(req, STATUS_BUSY);
    return;
  }
  fw_update_size = size;
  fw_update_active = true;
  fw_update_touch();
  fw_update_offset = 0;
  fw_update_buffer_reset();
  send_status_response(req, STATUS_OK);
}

static void handle_fw_chunk(const Frame& req) {
  if (!fw_update_active) {
    send_status_response(req, STATUS_BUSY);
    return;
  }
  if (req.len < 5) {
    fw_update_abort_local();
    send_status_response(req, STATUS_BAD_LEN);
    return;
  }
  const uint32_t offset = get_u32_le(req.payload);
  const uint8_t n = req.len - 4;
  if (offset != fw_update_offset) {
    if (offset < fw_update_offset && n <= fw_update_offset - offset) {
      fw_update_touch();
      send_status_response(req, STATUS_OK);
      return;
    }
    fw_update_abort_local();
    send_status_response(req, STATUS_BAD_VALUE);
    return;
  }
  if (n > UINT32_MAX - offset || (fw_update_size &&
      (offset > fw_update_size || n > fw_update_size - offset))) {
    fw_update_abort_local();
    send_status_response(req, STATUS_BAD_VALUE);
    return;
  }
  if (!fw_update_buffer_append(req.payload + 4, n)) {
    fw_update_abort_local();
    send_status_response(req, STATUS_BUSY);
    return;
  }
  fw_update_offset += n;
  fw_update_touch();
  send_status_response(req, STATUS_OK);
}

static void handle_fw_end(const Frame& req) {
  if (!fw_update_active) {
    send_status_response(req, STATUS_BUSY);
    return;
  }
  if (!fw_update_offset || (fw_update_size && fw_update_offset != fw_update_size)) {
    fw_update_abort_local();
    send_status_response(req, STATUS_BAD_VALUE);
    return;
  }
  const bool ok = fw_update_buffer_flush() && Update.end(fw_update_size == 0);
  if (!ok) fw_update_abort_local();
  fw_update_active = false;
  send_status_response(req, ok ? STATUS_OK : STATUS_BUSY);
  if (ok) {
    delay(300);
    ESP.restart();
  }
}

static void handle_fw_status(const Frame& req) {
  Frame resp;
  resp.dst = req.src;
  resp.src = module_addr;
  resp.seq = req.seq;
  resp.cmd = CMD_FW_STATUS | 0x80;
  resp.len = 6;
  resp.payload[0] = STATUS_OK;
  resp.payload[1] = fw_update_active ? 1 : 0;
  put_u32_le(resp.payload + 2, fw_update_offset);
  bus.send(resp);
}

static void handle_fw_abort(const Frame& req) {
  fw_update_abort_local();
  send_status_response(req, STATUS_OK);
}

static void copy_label_from_payload(const Frame& req) {
  uint8_t n = req.len;
  if (n > sizeof(module_label) - 1) n = sizeof(module_label) - 1;
  for (uint8_t i = 0; i < n; ++i) {
    char c = (char)req.payload[i];
    module_label[i] = ((uint8_t)c < 0x20 || c == '"' || c == '\\' || c == '<' || c == '>') ? ' ' : c;
  }
  module_label[n] = 0;
  while (n > 0 && module_label[n - 1] == ' ') module_label[--n] = 0;
}

static void handle_set_label(const Frame& req) {
  copy_label_from_payload(req);
  bool ok = true;
  if (module_label[0]) ok = prefs.putString("label", module_label) > 0;
  else prefs.remove("label");
  send_status_response(req, ok ? STATUS_OK : STATUS_BUSY);
}

static bool fan_output_configured() {
  if (!(hw_config.fan_flags & ofe_fanio::CHANNEL_ENABLED)) return false;
  if (fan_uses_relay() && hw_config.fan_enable_pin == ofe_fanio::PIN_UNUSED) return false;
  if (fan_uses_pwm() && hw_config.fan_pwm_pin == ofe_fanio::PIN_UNUSED) return false;
  return fan_uses_relay() || fan_uses_pwm();
}

static uint32_t advertised_caps() {
  uint32_t caps = CAP_FAULT_REPORT | CAP_FW_UPDATE | CAP_MODULE_LOCATE | CAP_POWER_SAVE | CAP_DESCRIPTOR | CAP_ENTITY_CONTROL;
  caps |= CAP_FILTER_SENSOR | CAP_PRESSURE_SENSOR | CAP_ANALOG_INPUT;
#if GENERIC_IO_ENABLE
  caps |= CAP_INPUT_KEYS | CAP_DIGITAL_OUTPUT;
#endif
  if (fan_output_configured()) {
    if (fan_uses_relay()) caps |= CAP_RELAY_OUTPUT;
#if FAN_PWM_ENABLE
    if (fan_uses_pwm()) caps |= CAP_PWM_OUTPUT;
#endif
#if FAN_TACHO_ENABLE
    if (hw_config.fan_tacho_pin != ofe_fanio::PIN_UNUSED) caps |= CAP_TACHO_INPUT;
#endif
  }
  return caps;
}

static void handle_info(const Frame& req) {
  Frame resp;
  resp.dst = req.src;
  resp.src = module_addr;
  resp.seq = req.seq;
  resp.cmd = CMD_INFO | 0x80;

  size_t o = 0;
  resp.payload[o++] = STATUS_OK;
  resp.payload[o++] = MODULE_FAN_IO_PRO;
  resp.payload[o++] = PROTOCOL_VERSION;
  put_u16_le(resp.payload + o, HW_VERSION); o += 2;
  resp.payload[o++] = FW_MAJOR;
  resp.payload[o++] = FW_MINOR;
  resp.payload[o++] = FW_PATCH;
  put_u64_le(resp.payload + o, module_uid()); o += 8;
  resp.payload[o++] = module_addr;
  resp.payload[o++] = 2;
  uint8_t suffix_len = (uint8_t)strlen(FW_SUFFIX);
  if (suffix_len > 7) suffix_len = 7;
  resp.payload[o++] = suffix_len;
  for (uint8_t i = 0; i < suffix_len && o < MAX_PAYLOAD; ++i) resp.payload[o++] = (uint8_t)FW_SUFFIX[i];
  const char* shown_name = module_label[0] ? module_label : ofe_module_default_name(MODULE_FAN_IO_PRO);
  while (*shown_name && o < MAX_PAYLOAD) resp.payload[o++] = (uint8_t)*shown_name++;
  resp.len = (uint8_t)o;
  bus.send(resp);
}

static void handle_caps(const Frame& req) {
  Frame resp;
  resp.dst = req.src;
  resp.src = module_addr;
  resp.seq = req.seq;
  resp.cmd = CMD_GET_CAPS | 0x80;
  resp.len = 5;
  resp.payload[0] = STATUS_OK;
  uint32_t caps = advertised_caps();
  put_u32_le(resp.payload + 1, caps);
  bus.send(resp);
}

static void handle_status(const Frame& req) {
  update_filter_sensor();
  Frame resp;
  resp.dst = req.src;
  resp.src = module_addr;
  resp.seq = req.seq;
  resp.cmd = CMD_GET_STATUS | 0x80;
  resp.len = 12;
  resp.payload[0] = STATUS_OK;
  resp.payload[1] = output_enabled ? 1 : 0;
  put_u16_le(resp.payload + 2, output_power);
  put_u16_le(resp.payload + 4, fan_rpm);
  put_u16_le(resp.payload + 6, fault_mask);
  put_u16_le(resp.payload + 8, filter_saturation_permille);
  put_u16_le(resp.payload + 10, (uint16_t)filter_pressure_raw);
  bus.send(resp);
}
static uint32_t discover_delay_ms(const Frame& req) {
  const uint64_t uid = module_uid();
  const uint8_t round = req.len ? req.payload[0] : req.seq;
  uint32_t mix = (uint32_t)uid ^ (uint32_t)(uid >> 32) ^ 0x9E3779B9UL;
  mix ^= (uint32_t)round * 0x85EBCA6BUL;
  mix ^= mix >> ((round & 7) + 3);
  mix *= 0xC2B2AE35UL;
  mix ^= mix >> 16;
  const uint8_t slot = (uint8_t)(mix & 0x3F);
  return 5UL + (uint32_t)slot * 6UL;
}

static void send_discover_response(uint8_t dst, uint8_t seq) {
  const uint64_t uid = module_uid();
  Frame resp;
  resp.dst = dst;
  resp.src = module_addr;
  resp.seq = seq;
  resp.cmd = CMD_DISCOVER_MODULES | 0x80;
  size_t o = 0;
  resp.payload[o++] = STATUS_OK;
  resp.payload[o++] = MODULE_FAN_IO_PRO;
  put_u64_le(resp.payload + o, uid); o += 8;
  resp.payload[o++] = module_addr;
  resp.payload[o++] = FW_MAJOR;
  resp.payload[o++] = FW_MINOR;
  resp.payload[o++] = FW_PATCH;
  uint32_t caps = advertised_caps();
  put_u32_le(resp.payload + o, caps); o += 4;
  resp.len = (uint8_t)o;
  bus.send(resp);
}

static void handle_discover(const Frame& req) {
  if (fw_update_active) return;
  discover_response_dst = req.src;
  discover_response_seq = req.seq;
  discover_response_due_ms = millis() + discover_delay_ms(req);
  discover_response_pending = true;
}

static void poll_pending_discover_response() {
  if (!discover_response_pending) return;
  if (fw_update_active) {
    discover_response_pending = false;
    return;
  }
  if ((int32_t)(millis() - discover_response_due_ms) < 0) return;
  discover_response_pending = false;
  send_discover_response(discover_response_dst, discover_response_seq);
}

static uint32_t join_delay_ms(uint8_t round) {
  const uint64_t uid = module_uid();
  uint32_t mix = (uint32_t)uid ^ (uint32_t)(uid >> 32) ^ ((uint32_t)round * 0x9E3779B9UL);
  mix ^= mix >> 16;
  return 300UL + (mix % 900UL);
}

static void send_join_announce() {
  Frame resp;
  resp.dst = ADDR_MASTER;
  resp.src = module_addr;
  resp.seq = 0;
  resp.cmd = CMD_DISCOVER_MODULES | 0x80;
  size_t o = 0;
  resp.payload[o++] = STATUS_OK;
  resp.payload[o++] = MODULE_FAN_IO_PRO;
  put_u64_le(resp.payload + o, module_uid()); o += 8;
  resp.payload[o++] = module_addr;
  resp.payload[o++] = FW_MAJOR;
  resp.payload[o++] = FW_MINOR;
  resp.payload[o++] = FW_PATCH;
  uint32_t caps = advertised_caps();
  put_u32_le(resp.payload + o, caps); o += 4;
  resp.len = (uint8_t)o;
  bus.send(resp);
}

static void poll_join_announce() {
  if (bus.uidDiscoveryAcknowledged()) { join_announce_left = 0; return; }
  if (!join_announce_left) return;
  if ((int32_t)(millis() - next_join_announce_ms) < 0) return;
  send_join_announce();
  --join_announce_left;
}

static void handle_set_address_uid(const Frame& req) {
  if (req.len < 9) return;
  const uint64_t target_uid = get_u64_le(req.payload);
  if (target_uid != module_uid()) return;
  const uint8_t next_addr = req.payload[8];
  if (!valid_module_addr(next_addr)) {
    send_status_response(req, STATUS_BAD_VALUE);
    return;
  }
  if (prefs.putUChar("addr", next_addr) != sizeof(uint8_t)) {
    send_status_response(req, STATUS_BUSY);
    return;
  }
  send_status_response(req, STATUS_OK);
  delay(20);
  module_addr = next_addr;
}

static bool configure_dynamic_hardware(bool detach_current) {
  // Release the old I2C pins before any new GPIO/PWM owner can claim them.
  pressure_i2c_started = false;
  pressure_sensor_ok = false;
  if (!Wire.end()) return false;
  virtual_leds.stop();
  if (detach_current && hw_config.fan_tacho_pin != ofe_fanio::PIN_UNUSED) detachInterrupt(digitalPinToInterrupt(hw_config.fan_tacho_pin));
  if ((hw_config.fan_flags & ofe_fanio::CHANNEL_ENABLED) && fan_uses_relay() && hw_config.fan_enable_pin != ofe_fanio::PIN_UNUSED) {
    pinMode(hw_config.fan_enable_pin, OUTPUT);
    write_enable_pin(false);
  }
  fan_pwm_detach();
  bool pwm_ok = true;
  if ((hw_config.fan_flags & ofe_fanio::CHANNEL_ENABLED) && fan_uses_pwm() && hw_config.fan_pwm_pin != ofe_fanio::PIN_UNUSED) {
    const uint8_t off_duty = (hw_config.fan_pwm_flags & ofe_fanio::FAN_PWM_ACTIVE_LOW) ? 255U : 0U;
    pwm_ok = fan_pwm_attach(hw_config.fan_pwm_pin);
    if (pwm_ok) fan_pwm_write(off_duty);
    else {
      // Keep the pin in a safe inactive state, but report the LEDC failure to
      // the caller. A hardware-editor COMMIT must never say OK when PWM could
      // not actually be attached.
      pinMode(hw_config.fan_pwm_pin, (hw_config.fan_pwm_flags & ofe_fanio::FAN_PWM_OPEN_DRAIN) ? OUTPUT_OPEN_DRAIN : OUTPUT);
      digitalWrite(hw_config.fan_pwm_pin, off_duty ? HIGH : LOW);
    }
  }
  for (uint8_t i = 0; i < ofe_fanio::MAX_INPUTS; ++i) {
    const ofe_fanio::ChannelConfig& ch = hw_config.inputs[i];
    if (!(ch.flags & ofe_fanio::CHANNEL_ENABLED) || ch.pin == ofe_fanio::PIN_UNUSED) continue;
    uint8_t mode = INPUT;
    if (ch.flags & ofe_fanio::CHANNEL_PULL_UP) mode = INPUT_PULLUP;
#ifdef INPUT_PULLDOWN
    else if (ch.flags & ofe_fanio::CHANNEL_PULL_DOWN) mode = INPUT_PULLDOWN;
#endif
    pinMode(ch.pin, mode);
  }
  reset_generic_input_state();
  for (uint8_t i = 0; i < ofe_fanio::MAX_OUTPUTS; ++i) {
    const ofe_fanio::ChannelConfig& ch = hw_config.outputs[i];
    if (!(ch.flags & ofe_fanio::CHANNEL_ENABLED) || ch.pin == ofe_fanio::PIN_UNUSED) continue;
    pinMode(ch.pin, OUTPUT);
  }
  io_output_mask &= ofe_fanio::enabledMask(hw_config.outputs, ofe_fanio::MAX_OUTPUTS);
  apply_generic_outputs();
  if (hw_config.fan_tacho_pin != ofe_fanio::PIN_UNUSED) {
    pinMode(hw_config.fan_tacho_pin, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(hw_config.fan_tacho_pin), tacho_isr, FALLING);
  }
  pressure_sensor_begin();
  dynamic_descriptor_dirty = true;
  return virtual_leds.configure(hw_config.leds) && pwm_ok;
}

static void descriptor_append(const char* fmt, ...) {
  const size_t used = strlen(dynamic_descriptor);
  if (used + 1 >= sizeof(dynamic_descriptor)) return;
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(dynamic_descriptor + used, sizeof(dynamic_descriptor) - used, fmt, ap);
  va_end(ap);
}

static const char* dynamic_descriptor_text() {
  if (!dynamic_descriptor_dirty && dynamic_descriptor[0]) return dynamic_descriptor;
  dynamic_descriptor[0] = 0;
  descriptor_append("led_schema=1\nled_pin=%u\nled_model=%u\nled_count=%u\nled_brightness=%u\n", hw_config.leds.pin, hw_config.leds.model, hw_config.leds.count, hw_config.leds.brightness);
  descriptor_append("led_effect_max=%u\nled_auto_white=1\n", ofe_fanio::LED_EFFECT_MAX);
  descriptor_append("led_channel_brightness=1\n");
  for (uint8_t i=0;i<ofe_fanio::LED_CHANNELS;++i) {const auto& c=hw_config.leds.channels[i];descriptor_append("led_ch%u=%u|%u|%u|%u|%u|%u|%u|%u|%u|%s\n",i,c.enabled,c.first,c.count,c.r,c.g,c.b,c.w,c.effect,c.period_ms,c.name);}
  for (uint8_t i=0;i<ofe_fanio::LED_CHANNELS;++i) descriptor_append("led_ch_brightness%u=%u\n",i,hw_config.leds.channel_brightness[i]);
  const bool use_pressure = hw_config.filter_mode == ofe_fanio::FILTER_PRESSURE || hw_config.filter_mode == ofe_fanio::FILTER_BOTH;
  const bool fan_configured = fan_output_configured();
  descriptor_append("fan_rpm_config=1\nfan_min_rpm=%u\n", hw_config.fan_min_rpm);
  // Filter runtime/mode entities stay stable; visibility is decided by the master.
  uint8_t count = 2U + (use_pressure ? 2U : 0U);
  const uint32_t led_enabled = ofe_fanio::ledEnabledMask(hw_config.leds);
  for(uint8_t i=0;i<ofe_fanio::LED_CHANNELS;++i)if(led_enabled&(uint32_t(1)<<i))++count;
  for (uint8_t i = 0; i < ofe_fanio::MAX_INPUTS; ++i) if (hw_config.inputs[i].flags & ofe_fanio::CHANNEL_ENABLED) ++count;
  for (uint8_t i = 0; i < ofe_fanio::MAX_OUTPUTS; ++i) if (hw_config.outputs[i].flags & ofe_fanio::CHANNEL_ENABLED) ++count;
  if (fan_configured) {
    ++count; // main enable
    if (fan_uses_pwm()) ++count;
    if (hw_config.fan_tacho_pin != ofe_fanio::PIN_UNUSED) ++count;
  }
  descriptor_append("schema=1\nmodule=Fan/IO Pro\nprofile=Hardware I/O Pro\nstation=Local GPIO\nlocal_bus=GPIO\nprofile_entities=%u\nprofile_slots=64\nsystem_entities=master_builtin\nprofile_active=yes\nfan_enabled=%u\nfan_active_low=%u\nfan_output_mode=%u\nfan_enable_active_low=%u\nfan_pwm_active_low=%u\nfan_pwm_open_drain=%u\nfan_min_power=%u\nfan_max_power=%u\nfan_pwm_frequency_hz=%u\nfilter_mode=%u\npressure_type=%u\npressure_pin_a=%u\npressure_pin_b=%u\npressure_i2c_address=%u\nfilter_lifetime_minutes=%lu\nentities:\n",
    count,
    fan_configured ? 1U : 0U,
    (hw_config.fan_enable_flags & ofe_fanio::FAN_ENABLE_ACTIVE_LOW) ? 1U : 0U,
    hw_config.fan_output_mode,
    (hw_config.fan_enable_flags & ofe_fanio::FAN_ENABLE_ACTIVE_LOW) ? 1U : 0U,
    (hw_config.fan_pwm_flags & ofe_fanio::FAN_PWM_ACTIVE_LOW) ? 1U : 0U,
    (hw_config.fan_pwm_flags & ofe_fanio::FAN_PWM_OPEN_DRAIN) ? 1U : 0U,
    hw_config.fan_min_power_percent, hw_config.fan_max_power_percent, fan_pwm_frequency_hz,
    hw_config.filter_mode, hw_config.pressure_type, hw_config.pressure_pin_a, hw_config.pressure_pin_b,
    hw_config.pressure_i2c_address, (unsigned long)hw_config.filter_lifetime_minutes);
  for (uint8_t i = 0; i < ofe_fanio::MAX_INPUTS; ++i) {
    const ofe_fanio::ChannelConfig& ch = hw_config.inputs[i];
    if (!(ch.flags & ofe_fanio::CHANNEL_ENABLED)) continue;
    descriptor_append("%u binary_sensor in%u ro source=profile access=ro role=main_input en=%s gpio=%u idx=%u active_low=%u pull=%s\n",
      20U + i, i + 1U, ch.name, ch.pin, i, (ch.flags & ofe_fanio::CHANNEL_ACTIVE_LOW) ? 1U : 0U,
      (ch.flags & ofe_fanio::CHANNEL_PULL_UP) ? "up" : ((ch.flags & ofe_fanio::CHANNEL_PULL_DOWN) ? "down" : "none"));
  }
  for (uint8_t i = 0; i < ofe_fanio::MAX_OUTPUTS; ++i) {
    const ofe_fanio::ChannelConfig& ch = hw_config.outputs[i];
    if (!(ch.flags & ofe_fanio::CHANNEL_ENABLED)) continue;
    descriptor_append("%u switch out%u rw source=profile access=rw role=output_enable en=%s gpio=%u idx=%u active_low=%u value_on=1 value_off=0\n",
      40U + i, i + 1U, ch.name, ch.pin, i, (ch.flags & ofe_fanio::CHANNEL_ACTIVE_LOW) ? 1U : 0U);
  }
  if (fan_configured) {
    descriptor_append("60 switch fan rw source=profile access=rw role=main_output_enable en=%s value_on=1 value_off=0 gpio=%u output_mode=%u active_low=%u\n",
      io_alias[4][0] ? io_alias[4] : "Luefter", fan_uses_relay() ? hw_config.fan_enable_pin : ofe_fanio::PIN_UNUSED,
      hw_config.fan_output_mode, (hw_config.fan_enable_flags & ofe_fanio::FAN_ENABLE_ACTIVE_LOW) ? 1U : 0U);
    if (fan_uses_pwm()) {
      descriptor_append("61 number power rw source=profile access=rw role=main_output_power en=Leistung unit=%% min=%u max=%u step=1 gpio=%u pwm_hz=%u active_low=%u drive=%s\n",
        hw_config.fan_min_power_percent, hw_config.fan_max_power_percent, hw_config.fan_pwm_pin, fan_pwm_frequency_hz,
        (hw_config.fan_pwm_flags & ofe_fanio::FAN_PWM_ACTIVE_LOW) ? 1U : 0U,
        (hw_config.fan_pwm_flags & ofe_fanio::FAN_PWM_OPEN_DRAIN) ? "open_drain" : "push_pull");
    }
    if (hw_config.fan_tacho_pin != ofe_fanio::PIN_UNUSED) {
      descriptor_append("62 sensor rpm ro source=profile access=ro en=Drehzahl unit=rpm gpio=%u ppr=%u\n", hw_config.fan_tacho_pin, hw_config.tacho_pulses_per_rev);
    }
  }
  if (use_pressure) {
    descriptor_append("63 sensor pressure ro source=profile access=ro en=Druck unit=raw\n");
    descriptor_append("66 sensor filter_saturation ro source=profile access=ro en=Filtersaettigung unit=%% scale=10\n");
  }
  descriptor_append("64 sensor filter_runtime ro source=profile access=ro en=Filterbetriebszeit unit=min tb=m tf=dhm\n");
  descriptor_append("67 select filter_mode ro source=profile access=ro en=Filtermodus options=Aus|Laufzeit|Drucksensor|Beides values=0|1|2|3\n");
  for(uint8_t i=0;i<ofe_fanio::LED_CHANNELS;++i)if(led_enabled&(uint32_t(1)<<i))descriptor_append("%u switch led%u rw source=profile access=rw role=indicator en=%s value_on=1 value_off=0\n",ofe_fanio::LED_ENTITY_FIRST+i,i+1,hw_config.leds.channels[i].name);
  dynamic_descriptor_dirty = false;
  return dynamic_descriptor;
}

static uint32_t descriptor_hash(const char* text) {
  uint32_t hash = 2166136261UL;
  while (text && *text) { hash ^= (uint8_t)*text++; hash *= 16777619UL; }
  return hash;
}

static void handle_descriptor_get(const Frame& req) {
  const char* text = dynamic_descriptor_text();
  const size_t text_len = strlen(text);
  const uint8_t chunk_size = MAX_PAYLOAD - 8;
  const uint8_t chunks = (uint8_t)((text_len + chunk_size - 1U) / chunk_size);
  const uint8_t chunk = req.len ? req.payload[0] : 0;
  if (chunk >= chunks) { send_status_response(req, STATUS_BAD_VALUE); return; }
  Frame resp;
  resp.dst = req.src; resp.src = module_addr; resp.seq = req.seq; resp.cmd = CMD_DESCRIPTOR_GET | 0x80;
  uint8_t o = 0;
  resp.payload[o++] = STATUS_OK; resp.payload[o++] = 1;
  put_u32_le(resp.payload + o, descriptor_hash(text)); o += 4;
  resp.payload[o++] = chunk; resp.payload[o++] = chunks;
  const size_t offset = (size_t)chunk * chunk_size;
  const size_t left = text_len - offset;
  const size_t n = left < chunk_size ? left : chunk_size;
  memcpy(resp.payload + o, text + offset, n); o += (uint8_t)n;
  resp.len = o; bus.send(resp);
}

static bool entity_append_u32(uint8_t* payload, uint8_t& o, uint8_t id, uint32_t value) {
  if ((uint16_t)o + 8U > MAX_PAYLOAD) return false;
  payload[o++] = id; payload[o++] = 4; put_u16_le(payload + o, 0); o += 2; put_u32_le(payload + o, value); o += 4;
  return true;
}

static bool entity_append_bool(uint8_t* payload, uint8_t& o, uint8_t id, bool value) {
  if ((uint16_t)o + 5U > MAX_PAYLOAD) return false;
  payload[o++] = id; payload[o++] = 1; put_u16_le(payload + o, 0); o += 2; payload[o++] = value ? 1 : 0;
  return true;
}

static void handle_entity_get(const Frame& req) {
  update_generic_inputs();
  update_filter_sensor();
  update_filter_runtime();
  const uint8_t wanted = req.len ? req.payload[0] : 0;
  Frame resp;
  resp.dst = req.src; resp.src = module_addr; resp.seq = req.seq; resp.cmd = CMD_ENTITY_GET | 0x80;
  uint8_t o = 0; resp.payload[o++] = STATUS_OK; const uint8_t cp = o++; uint8_t count = 0;
  for (uint8_t i = 0; i < ofe_fanio::MAX_INPUTS; ++i) if ((hw_config.inputs[i].flags & ofe_fanio::CHANNEL_ENABLED) && (!wanted || wanted == 20U + i)) count += entity_append_bool(resp.payload, o, 20U + i, ((io_input_mask >> i) & 1U) != 0);
  for (uint8_t i = 0; i < ofe_fanio::MAX_OUTPUTS; ++i) if ((hw_config.outputs[i].flags & ofe_fanio::CHANNEL_ENABLED) && (!wanted || wanted == 40U + i)) count += entity_append_bool(resp.payload, o, 40U + i, ((io_output_mask >> i) & 1U) != 0);
  if (fan_output_configured()) {
    if (!wanted || wanted == 60) count += entity_append_bool(resp.payload, o, 60, output_enabled);
    if (fan_uses_pwm() && (!wanted || wanted == 61)) count += entity_append_u32(resp.payload, o, 61, output_power / 10U);
    if (hw_config.fan_tacho_pin != ofe_fanio::PIN_UNUSED && (!wanted || wanted == 62)) count += entity_append_u32(resp.payload, o, 62, fan_rpm);
  }
  const bool use_pressure = hw_config.filter_mode == ofe_fanio::FILTER_PRESSURE || hw_config.filter_mode == ofe_fanio::FILTER_BOTH;
  if (use_pressure && (!wanted || wanted == 63)) count += entity_append_u32(resp.payload, o, 63, (uint16_t)filter_pressure_raw);
  // Publish the frozen runtime values continuously. The counter itself only advances
  // in FILTER_RUNTIME/FILTER_BOTH; the master decides whether these values are visible.
  if (!wanted || wanted == 64) count += entity_append_u32(resp.payload, o, 64, filter_runtime_minutes);
  if (use_pressure && (!wanted || wanted == 66)) count += entity_append_u32(resp.payload, o, 66, filter_saturation_permille);
  if (!wanted || wanted == 67) count += entity_append_u32(resp.payload, o, 67, hw_config.filter_mode);
  const uint32_t led_enabled=ofe_fanio::ledEnabledMask(hw_config.leds);
  if(!wanted||wanted==ofe_fanio::LED_ENTITY_BANK){
    if(led_enabled&&(uint16_t)o+12U<=MAX_PAYLOAD){
      resp.payload[o++]=ofe_fanio::LED_ENTITY_BANK;resp.payload[o++]=8;put_u16_le(resp.payload+o,0);o+=2;
      put_u32_le(resp.payload+o,virtual_leds.mask()&led_enabled);o+=4;put_u32_le(resp.payload+o,led_enabled);o+=4;++count;
    }
  }else if(wanted>=ofe_fanio::LED_ENTITY_FIRST&&wanted<ofe_fanio::LED_ENTITY_FIRST+ofe_fanio::LED_CHANNELS){
    const uint32_t bit=uint32_t(1)<<(wanted-ofe_fanio::LED_ENTITY_FIRST);
    if(led_enabled&bit)count+=entity_append_bool(resp.payload,o,wanted,(virtual_leds.mask()&bit)!=0);
  }
  resp.payload[cp] = count; resp.len = o; bus.send(resp);
}

static long entity_value(const Frame& req) {
  if (req.len < 3 || !req.payload[1]) return 0;
  const uint8_t value_len = req.payload[1];
  if (value_len == 1 && req.len >= 3) {
    const uint8_t raw = req.payload[2];
    // Entity commands can arrive as textual Web/Display values ("0"/"1")
    // or as the compact binary bool used by bus-side callers. Never interpret
    // ASCII '0' (0x30) as true simply because the byte itself is non-zero.
    if (raw == 0 || raw == '0') return 0;
    if (raw == 1 || raw == '1') return 1;
  }
  if (value_len == 4 && req.len >= 6) return (long)get_u32_le(req.payload + 2);
  char text[16];
  const uint8_t n = min((uint8_t)(sizeof(text) - 1), value_len);
  memcpy(text, req.payload + 2, n); text[n] = 0;
  return atol(text);
}

static void handle_entity_set(const Frame& req) {
  if (req.len < 2 || req.len != (uint8_t)(req.payload[1] + 2U)) { send_status_response(req, STATUS_BAD_LEN); return; }
  const uint8_t id = req.payload[0];
  const long value = entity_value(req);
  if(id>=ofe_fanio::LED_ENTITY_FIRST&&id<ofe_fanio::LED_ENTITY_FIRST+ofe_fanio::LED_CHANNELS){
    const uint8_t index=id-ofe_fanio::LED_ENTITY_FIRST;
    if(!(ofe_fanio::ledEnabledMask(hw_config.leds)&(uint32_t(1)<<index))){send_status_response(req,STATUS_BAD_VALUE);return;}
    virtual_leds.setChannel(index,value!=0);send_status_response(req,STATUS_OK);return;
  }
  if (id >= 40 && id < 40 + ofe_fanio::MAX_OUTPUTS && (hw_config.outputs[id - 40].flags & ofe_fanio::CHANNEL_ENABLED)) {
    const uint16_t bit = (uint16_t)(1U << (id - 40));
    io_output_mask = value ? (io_output_mask | bit) : (io_output_mask & ~bit);
    apply_generic_outputs(); send_status_response(req, STATUS_OK); return;
  }
  if (id == 60 || id == 61) {
    if (!fan_output_configured()) { send_status_response(req, STATUS_NOT_SUPPORTED); return; }
    if (id == 60) {
      set_fan_output_enabled(value != 0);
      apply_output();
      send_status_response(req, STATUS_OK);
      return;
    }
    if (!fan_uses_pwm()) { send_status_response(req, STATUS_NOT_SUPPORTED); return; }
    output_power = clamp_output_power_to_config((uint16_t)constrain(value, 1L, 100L) * 10U);
    remember_output_power(output_power);
    apply_output();
    send_status_response(req, STATUS_OK);
    return;
  }
  send_status_response(req, STATUS_NOT_SUPPORTED);
}

static Status commit_io_config_candidate(const ofe_fanio::HardwareConfig& candidate, uint16_t candidate_pwm_frequency_hz) {
  const bool pro_module = true;
  static ofe_fanio::HardwareConfig next;
  next = candidate;
  next.checksum = ofe_fanio::checksum(next);
  if (!fan_pwm_frequency_valid(candidate_pwm_frequency_hz) || !ofe_fanio::validate(next, pro_module)) return STATUS_BAD_VALUE;

  // Preserve the complete live state so a failed LEDC attach or NVS write can
  // roll back without leaving a half-applied hardware map behind.
  static ofe_fanio::HardwareConfig old_config;
  old_config = hw_config;
  const uint32_t old_led_mask = virtual_leds.mask();
  const uint16_t old_pwm_frequency_hz = fan_pwm_frequency_hz;
  const bool old_output_enabled = output_enabled;
  const uint16_t old_output_power = output_power;
  const uint16_t old_manual_output_power = manual_output_power;
  const uint16_t old_io_output_mask = io_output_mask;

  output_off();
  if (hw_config.fan_tacho_pin != ofe_fanio::PIN_UNUSED) detachInterrupt(digitalPinToInterrupt(hw_config.fan_tacho_pin));
  hw_config = next;
  fan_pwm_frequency_hz = candidate_pwm_frequency_hz;
  manual_output_power = clamp_output_power_to_config(manual_output_power);
  output_power = clamp_output_power_to_config(output_power);

  // This is a real hardware preflight. If LEDC cannot represent/attach the
  // requested PWM configuration, do not persist it and restore the old map.
  if (!configure_dynamic_hardware(false)) {
    if (hw_config.fan_tacho_pin != ofe_fanio::PIN_UNUSED) detachInterrupt(digitalPinToInterrupt(hw_config.fan_tacho_pin));
    fan_pwm_detach();
    hw_config = old_config;
    fan_pwm_frequency_hz = old_pwm_frequency_hz;
    manual_output_power = old_manual_output_power;
    output_power = old_output_power;
    io_output_mask = old_io_output_mask;
    output_enabled = old_output_enabled;
    configure_dynamic_hardware(false);
    virtual_leds.setMask(old_led_mask);
    apply_generic_outputs();
    apply_output();
    return STATUS_BAD_VALUE;
  }

  static ofe_fanio::HardwareConfig stored;
  stored = hw_config;
  const bool config_saved = ofe_fanio::save(prefs, stored, pro_module);
  const bool frequency_saved = config_saved && prefs.putUInt("pwm_freq", fan_pwm_frequency_hz) == sizeof(uint32_t);
  if (!frequency_saved) {
    // NVS is not transactional across keys. Restore both old values best-effort
    // before returning an error, while the active RAM/hardware state is also
    // rolled back below.
    static ofe_fanio::HardwareConfig rollback_store;
    rollback_store = old_config;
    ofe_fanio::save(prefs, rollback_store, pro_module);
    prefs.putUInt("pwm_freq", old_pwm_frequency_hz);

    if (hw_config.fan_tacho_pin != ofe_fanio::PIN_UNUSED) detachInterrupt(digitalPinToInterrupt(hw_config.fan_tacho_pin));
    fan_pwm_detach();
    hw_config = old_config;
    fan_pwm_frequency_hz = old_pwm_frequency_hz;
    manual_output_power = old_manual_output_power;
    output_power = old_output_power;
    io_output_mask = old_io_output_mask;
    output_enabled = old_output_enabled;
    configure_dynamic_hardware(false);
    virtual_leds.setMask(old_led_mask);
    apply_generic_outputs();
    apply_output();
    return STATUS_BUSY;
  }

  // Deliberately leave outputs OFF after a hardware-map change, matching the
  // previous editor behaviour. The next master synchronization enables the
  // selected main output again if required.
  output_enabled = false;
  io_output_mask = 0;
  apply_output();
  apply_generic_outputs();
  dynamic_descriptor_dirty = true;
  filter_runtime_last_ms = millis();
  update_filter_sensor();
  update_filter_runtime();
  return STATUS_OK;
}

static void handle_io_config(const Frame& req) {
  if (!req.len) { send_status_response(req, STATUS_BAD_LEN); return; }
  const bool pro_module = true;
  const uint8_t action = req.payload[0];

  if (action == IO_CONFIG_BEGIN) {
    if (req.len != 1) { send_status_response(req, STATUS_BAD_LEN); return; }
    io_config_pending = hw_config;
    io_config_pending_pwm_frequency_hz = fan_pwm_frequency_hz;
    io_config_transaction_active = true;
    io_config_transaction_last_ms = millis();
    send_status_response(req, STATUS_OK);
    return;
  }
  if (action == IO_CONFIG_ABORT) {
    if (req.len != 1) { send_status_response(req, STATUS_BAD_LEN); return; }
    io_config_transaction_active = false;
    send_status_response(req, STATUS_OK);
    return;
  }
  if (action == IO_CONFIG_COMMIT) {
    if (req.len != 1) { send_status_response(req, STATUS_BAD_LEN); return; }
    if (!io_config_transaction_active) { send_status_response(req, STATUS_BAD_VALUE); return; }
    const Status status = commit_io_config_candidate(io_config_pending, io_config_pending_pwm_frequency_hz);
    if (status == STATUS_OK) io_config_transaction_active = false;
    io_config_transaction_last_ms = millis();
    send_status_response(req, status);
    return;
  }

  static ofe_fanio::HardwareConfig next;
  next = io_config_transaction_active ? io_config_pending : hw_config;
  uint16_t next_pwm_frequency_hz = io_config_transaction_active ? io_config_pending_pwm_frequency_hz : fan_pwm_frequency_hz;

  if (action == 0x08) {
    if(req.len!=6){send_status_response(req,STATUS_BAD_LEN);return;}
    next.leds.pin=req.payload[1];next.leds.model=req.payload[2];next.leds.brightness=req.payload[3];next.leds.count=get_u16_le(req.payload+4);
  } else if (action == 0x09) {
    if(req.len<14||req.len>32||req.payload[1]>=ofe_fanio::LED_CHANNELS){send_status_response(req,STATUS_BAD_LEN);return;}
    auto& c=next.leds.channels[req.payload[1]];c.enabled=req.payload[2];c.first=get_u16_le(req.payload+3);c.count=get_u16_le(req.payload+5);c.r=req.payload[7];c.g=req.payload[8];c.b=req.payload[9];c.w=req.payload[10];c.effect=req.payload[11];c.period_ms=get_u16_le(req.payload+12);
    char name[19]={0};memcpy(name,req.payload+14,req.len-14);ofe_fanio::copyName(c.name,name);
  } else if (action == 0x0A) {
    if(req.len!=3){send_status_response(req,STATUS_BAD_LEN);return;}
    if(req.payload[1]>=ofe_fanio::LED_CHANNELS||req.payload[2]>100){send_status_response(req,STATUS_BAD_VALUE);return;}
    next.leds.channel_brightness[req.payload[1]]=req.payload[2];
  } else if (action == IO_CONFIG_CHANNEL) {
    if (req.len < 7) { send_status_response(req, STATUS_BAD_LEN); return; }
    const bool output = req.payload[1] != 0;
    const uint8_t index = req.payload[2];
    if (index >= (output ? ofe_fanio::MAX_OUTPUTS : ofe_fanio::MAX_INPUTS)) { send_status_response(req, STATUS_BAD_VALUE); return; }
    ofe_fanio::ChannelConfig& ch = output ? next.outputs[index] : next.inputs[index];
    ch.pin = req.payload[4];
    ch.flags = req.payload[3] ? ofe_fanio::CHANNEL_ENABLED : 0;
    if (req.payload[5]) ch.flags |= ofe_fanio::CHANNEL_ACTIVE_LOW;
    if (!output && req.payload[6] == 1) ch.flags |= ofe_fanio::CHANNEL_PULL_UP;
    if (!output && req.payload[6] == 2) ch.flags |= ofe_fanio::CHANNEL_PULL_DOWN;
    if (req.len > 7) { char label[20]; const uint8_t n = min((uint8_t)19, (uint8_t)(req.len - 7)); memcpy(label, req.payload + 7, n); label[n] = 0; ofe_fanio::copyName(ch.name, label); }
    if (!ch.name[0]) {
      char fallback[8];
      snprintf(fallback, sizeof(fallback), "%s%u", output ? "OUT" : "IN", (unsigned)index + 1U);
      ofe_fanio::copyName(ch.name, fallback);
    }
  } else if (action == IO_CONFIG_FAN) {
    if (req.len != 7 && req.len != 9 && req.len != 14 && req.len != 16) { send_status_response(req, STATUS_BAD_LEN); return; }
    next.fan_enable_pin = req.payload[1]; next.fan_pwm_pin = req.payload[2]; next.fan_tacho_pin = req.payload[3];
    next.fan_flags = req.payload[4] ? ofe_fanio::CHANNEL_ENABLED : 0;
    next.tacho_pulses_per_rev = req.payload[6];
    const bool legacy_active_low = req.payload[5] != 0;
    next.fan_output_mode = ofe_fanio::inferFanOutputMode(next.fan_enable_pin, next.fan_pwm_pin);
    next.fan_enable_flags = legacy_active_low ? ofe_fanio::FAN_ENABLE_ACTIVE_LOW : 0;
    next.fan_pwm_flags = (next.fan_pwm_flags & ofe_fanio::FAN_PWM_OPEN_DRAIN) |
      (legacy_active_low ? ofe_fanio::FAN_PWM_ACTIVE_LOW : 0);
    if (req.len >= 9) {
      const uint16_t requested_pwm_frequency_hz = get_u16_le(req.payload + 7);
      if (!fan_pwm_frequency_valid(requested_pwm_frequency_hz)) { send_status_response(req, STATUS_BAD_VALUE); return; }
      next_pwm_frequency_hz = requested_pwm_frequency_hz;
    }
    if (req.len >= 14) {
      next.fan_output_mode = req.payload[9];
      next.fan_enable_flags = req.payload[10] ? ofe_fanio::FAN_ENABLE_ACTIVE_LOW : 0;
      next.fan_pwm_flags = req.payload[11] & (ofe_fanio::FAN_PWM_ACTIVE_LOW | ofe_fanio::FAN_PWM_OPEN_DRAIN);
      next.fan_min_power_percent = req.payload[12];
      next.fan_max_power_percent = req.payload[13];
    }
    if (req.len == 16) next.fan_min_rpm = get_u16_le(req.payload + 14);
  } else if (action == IO_CONFIG_FILTER) {
    if (!pro_module || req.len != 10) { send_status_response(req, pro_module ? STATUS_BAD_LEN : STATUS_NOT_SUPPORTED); return; }
    next.filter_mode = req.payload[1]; next.pressure_type = req.payload[2]; next.pressure_pin_a = req.payload[3];
    next.pressure_pin_b = req.payload[4]; next.pressure_i2c_address = req.payload[5];
    next.filter_lifetime_minutes = get_u32_le(req.payload + 6);
  } else if (action == IO_CONFIG_RESET) {
    ofe_fanio::defaults(next, pro_module);
    next_pwm_frequency_hz = FAN_PWM_DEFAULT_FREQUENCY_HZ;
  } else { send_status_response(req, STATUS_NOT_SUPPORTED); return; }

  next.checksum = ofe_fanio::checksum(next);
  if (io_config_transaction_active) {
    // Intermediate transaction states may temporarily reuse a GPIO that will
    // be moved by a later CHANNEL write. Full cross-channel validation belongs
    // to COMMIT, when the final map is complete.
    io_config_pending = next;
    io_config_pending_pwm_frequency_hz = next_pwm_frequency_hz;
    io_config_transaction_last_ms = millis();
    send_status_response(req, STATUS_OK);
    return;
  }

  const Status status = commit_io_config_candidate(next, next_pwm_frequency_hz);
  send_status_response(req, status);
}

static const char* io_alias_key(uint8_t ch) {
  switch (ch) {
    case 0: return "ia0";
    case 1: return "ia1";
    case 2: return "oa0";
    case 3: return "oa1";
    case 4: return "ma0";
    default: return "iax";
  }
}

static void clean_io_alias(char* dst, size_t dst_len, const uint8_t* src, uint8_t len) {
  if (!dst || dst_len == 0) return;
  size_t o = 0;
  for (uint8_t i = 0; i < len && o + 1 < dst_len; ++i) {
    char c = (char)src[i];
    if (c < 32 || c == 127) continue;
    if (c == '"' || c == '\'' || c == '<' || c == '>') continue;
    dst[o++] = c;
  }
  while (o > 0 && dst[o - 1] == ' ') --o;
  dst[o] = 0;
}

static const char* current_io_alias(uint8_t ch) {
  if (ch < 2) return hw_config.inputs[ch].name;
  if (ch < 4) return hw_config.outputs[ch - 2].name;
  return io_alias[4];
}

static uint8_t io_alias_len(uint8_t ch) {
  const char* alias = current_io_alias(ch);
  uint8_t n = 0;
  while (n < 18 && alias[n]) ++n;
  return n;
}

static void append_io_aliases(uint8_t* payload, uint8_t& o) {
  for (uint8_t ch = 0; ch < 5; ++ch) {
    const uint8_t n = io_alias_len(ch);
    payload[o++] = n;
    if (n) {
      memcpy(payload + o, current_io_alias(ch), n);
      o += n;
    }
  }
}

static void handle_io_label(const Frame& req) {
  if (req.len < 1) {
    send_status_response(req, STATUS_BAD_LEN);
    return;
  }
  const uint8_t ch = req.payload[0];
  if (ch >= 5) {
    send_status_response(req, STATUS_BAD_VALUE);
    return;
  }
  clean_io_alias(io_alias[ch], sizeof(io_alias[ch]), req.payload + 1, req.len - 1);
  bool ok = true;
  if (io_alias[ch][0]) ok = prefs.putString(io_alias_key(ch), io_alias[ch]) > 0;
  else prefs.remove(io_alias_key(ch));
  if (ch < 2) {
    ofe_fanio::copyName(hw_config.inputs[ch].name, io_alias[ch][0] ? io_alias[ch] : (ch ? "IN2" : "IN1"));
    ok = ofe_fanio::save(prefs, hw_config, true) && ok;
    dynamic_descriptor_dirty = true;
  } else if (ch < 4) {
    const uint8_t index = ch - 2;
    ofe_fanio::copyName(hw_config.outputs[index].name, io_alias[ch][0] ? io_alias[ch] : (index ? "OUT2" : "OUT1"));
    ok = ofe_fanio::save(prefs, hw_config, true) && ok;
    dynamic_descriptor_dirty = true;
  }
  send_status_response(req, ok ? STATUS_OK : STATUS_BUSY);
}

static void handle_get_io(const Frame& req) {
  update_generic_inputs();
  Frame resp;
  resp.dst = req.src;
  resp.src = module_addr;
  resp.seq = req.seq;
  resp.cmd = CMD_GET_IO | 0x80;
  uint8_t o = 0;
  resp.payload[o++] = STATUS_OK;
  put_u16_le(resp.payload + o, io_input_mask); o += 2;
  put_u16_le(resp.payload + o, io_output_mask); o += 2;
  put_u16_le(resp.payload + o, fault_mask); o += 2;

  // Backward compatibility:
  // - old Master sends no request payload -> include aliases exactly as before
  // - compact live polls may request a rising-edge latch in bytes 7..8
  // - scan/config sends IO_QUERY_INCLUDE_ALIASES -> include all aliases
  const bool include_aliases =
    req.len == 0 || (req.payload[0] & IO_QUERY_INCLUDE_ALIASES) != 0;
  const bool include_events =
    req.len > 0 && (req.payload[0] & IO_QUERY_INCLUDE_EVENTS) != 0;
  uint16_t delivered_events = 0;
  if (include_aliases) {
    append_io_aliases(resp.payload, o);
  } else if (include_events) {
    delivered_events = io_input_event_mask;
    put_u16_le(resp.payload + o, delivered_events); o += 2;
  }

  resp.len = o;
  bus.send(resp);
  if (delivered_events) io_input_event_mask &= (uint16_t)~delivered_events;
}

static void handle_set_io(const Frame& req) {
  if (req.len != 4) {
    send_status_response(req, STATUS_BAD_LEN);
    return;
  }
  const uint16_t mask = get_u16_le(req.payload);
  const uint16_t value = get_u16_le(req.payload + 2);
  io_output_mask = (io_output_mask & ~mask) | (value & mask);
  io_output_mask &= ofe_fanio::enabledMask(hw_config.outputs, ofe_fanio::MAX_OUTPUTS);
  apply_generic_outputs();
  send_status_response(req, STATUS_OK);
}

static void record_loop_time(uint32_t busy_us) {
  if (busy_us > loop_max_us) loop_max_us = busy_us;
  const uint32_t now = millis();
  if ((uint32_t)(now - loop_window_ms) >= 1000UL) {
    uint32_t max_ms = (loop_max_us + 999UL) / 1000UL;
    if (max_ms > 65535UL) max_ms = 65535UL;
    loop_max_ms = (uint16_t)max_ms;
    sample_cpu_load();
    loop_window_ms = now;
    loop_max_us = 0;
  }
}

static void append_system_telemetry(uint8_t* payload, uint8_t& o) {
  put_u32_le(payload + o, ESP.getFreeHeap()); o += 4;
  put_u32_le(payload + o, ESP.getMinFreeHeap()); o += 4;
  put_u32_le(payload + o, monotonic_uptime_seconds()); o += 4;
  payload[o++] = cpu_load_pct;
  put_u16_le(payload + o, loop_max_ms); o += 2;
}

static void load_filter_calibration() {
  filter_sensor_enabled = prefs.getBool("f_enabled", false);
  filter_zero_raw = prefs.getShort("f_zero", 0);
  filter_clean_raw = prefs.getShort("f_clean", 0);
  filter_warn_raw = prefs.getShort("f_warn", 350);
  filter_full_raw = prefs.getShort("f_full", 500);
  // Filter presence is no longer a separately configurable state. Older
  // firmware could persist f_present=false, which then produced a hidden
  // FILTER_MISSING fault forever after the UI control was removed.
  filter_present = true;
  prefs.remove("f_present");
  filter_runtime_minutes = prefs.getULong("f_runtime", 0);
  if (filter_warn_raw <= filter_clean_raw) filter_warn_raw = filter_clean_raw + 250;
  if (filter_full_raw <= filter_warn_raw) filter_full_raw = filter_warn_raw + 150;
}

static void save_filter_calibration() {
  prefs.putBool("f_enabled", filter_sensor_enabled);
  prefs.putShort("f_zero", filter_zero_raw);
  prefs.putShort("f_clean", filter_clean_raw);
  prefs.putShort("f_warn", filter_warn_raw);
  prefs.putShort("f_full", filter_full_raw);
}

static void handle_pro_calibration(const Frame& req) {
  if (req.len < 1) {
    send_status_response(req, STATUS_BAD_LEN);
    return;
  }
  const uint8_t action = req.payload[0];
  // Pressure-sensor enable/filter mode is owned by the Hardware Designer.
  // Calibration commands must never change hw_config.filter_mode.
  if (action == 6) {
    // Legacy "filter present" control was removed from the product model.
    // Reject it explicitly so an old client cannot recreate a hidden state.
    send_status_response(req, STATUS_NOT_SUPPORTED);
    return;
  }
  if (action == 7) {
    // Dedicated runtime reset. Unlike calibration action 4 this deliberately
    // keeps sensor calibration, pressure thresholds and filter mode intact.
    if (req.len != 1) {
      send_status_response(req, STATUS_BAD_LEN);
      return;
    }
    update_filter_runtime();
    if (prefs.putULong("f_runtime", 0) != sizeof(uint32_t)) {
      send_status_response(req, STATUS_BUSY);
      return;
    }
    filter_runtime_minutes = 0;
    filter_runtime_ms_remainder = 0;
    filter_runtime_dirty = false;
    filter_runtime_save_due_ms = 0;
    filter_runtime_fault_mask = 0;
    apply_filter_fault_sources();
    // Re-apply a real pressure-based filter warning immediately in BOTH mode.
    update_filter_sensor();
    send_status_response(req, STATUS_OK);
    return;
  }

  update_filter_sensor();
  switch (action) {
    case 1:
      if (!filter_sensor_enabled || !pressure_sensor_ok) {
        send_status_response(req, STATUS_NOT_SUPPORTED);
        return;
      }
      filter_zero_raw = filter_pressure_raw;
      save_filter_calibration();
      send_status_response(req, STATUS_OK);
      break;
    case 2:
      if (!filter_sensor_enabled || !pressure_sensor_ok) {
        send_status_response(req, STATUS_NOT_SUPPORTED);
        return;
      }
      filter_clean_raw = filter_pressure_raw - filter_zero_raw;
      if (filter_clean_raw < 0) filter_clean_raw = 0;
      if (filter_warn_raw <= filter_clean_raw) filter_warn_raw = filter_clean_raw + 250;
      if (filter_full_raw <= filter_warn_raw) filter_full_raw = filter_warn_raw + 150;
      save_filter_calibration();
      send_status_response(req, STATUS_OK);
      break;
    case 3:
      if (req.len != 5) {
        send_status_response(req, STATUS_BAD_LEN);
        return;
      }
      filter_warn_raw = (int16_t)get_u16_le(req.payload + 1);
      filter_full_raw = (int16_t)get_u16_le(req.payload + 3);
      if (filter_warn_raw <= filter_clean_raw) filter_warn_raw = filter_clean_raw + 1;
      if (filter_full_raw <= filter_warn_raw) filter_full_raw = filter_warn_raw + 1;
      save_filter_calibration();
      send_status_response(req, STATUS_OK);
      break;
    case 4:
      // Reset pressure calibration only. Filter mode and operating time belong
      // to separate Hardware Designer / runtime-reset controls and stay intact.
      filter_zero_raw = 0;
      filter_clean_raw = 0;
      filter_warn_raw = 350;
      filter_full_raw = 500;
      filter_present = true;
      clear_filter_faults();
      update_filter_sensor();
      update_filter_runtime();
      save_filter_calibration();
      send_status_response(req, STATUS_OK);
      break;
    default:
      send_status_response(req, STATUS_BAD_VALUE);
      break;
  }
}
static void handle_telemetry(const Frame& req) {
  Frame resp;
  resp.dst = req.src;
  resp.src = module_addr;
  resp.seq = req.seq;
  resp.cmd = CMD_GET_TELEMETRY | 0x80;
  uint8_t o = 0;
  resp.payload[o++] = STATUS_OK;
  resp.payload[o++] = MODULE_FAN_IO_PRO;
  append_system_telemetry(resp.payload, o);
  update_filter_sensor();
  put_u16_le(resp.payload + o, filter_saturation_permille); o += 2;
  put_u16_le(resp.payload + o, (uint16_t)filter_pressure_raw); o += 2;
  put_u16_le(resp.payload + o, (uint16_t)filter_zero_raw); o += 2;
  put_u16_le(resp.payload + o, (uint16_t)filter_clean_raw); o += 2;
  put_u16_le(resp.payload + o, (uint16_t)filter_warn_raw); o += 2;
  put_u16_le(resp.payload + o, (uint16_t)filter_full_raw); o += 2;
  resp.payload[o++] = filter_status_flags();
  resp.payload[o++] = filter_calibration_quality();
  resp.payload[o++] = (uint8_t)ofe_status_leds.busEvent();
  resp.payload[o++] = (uint8_t)ofe_status_leds.moduleEvent();
  // v1.1.58+: stable filter-runtime telemetry. The master needs these values
  // for the module card even when the descriptor body is omitted from the
  // high-frequency /state response or ENTITY_GET repair is still pending.
  update_filter_runtime();
  resp.payload[o++] = hw_config.filter_mode;
  put_u32_le(resp.payload + o, filter_runtime_minutes); o += 4;
  put_u32_le(resp.payload + o, hw_config.filter_lifetime_minutes); o += 4;
  resp.len = o;
  bus.send(resp);
}
static uint8_t status_led_sync_brightness(uint8_t pct) {
  pct = constrain(pct, (uint8_t)10, (uint8_t)100);
  return (uint8_t)((uint16_t)pct * 255U / 100U);
}

static void handle_led_sync(const Frame& req) {
  if (req.src != ADDR_MASTER || req.len < 6) return;
  const uint32_t now = millis();
  // Broadcasts keep an established link alive, but cannot discover this module.
  if (last_master_ms && uint32_t(now - last_master_ms) <= OFE_STATUS_LED_MASTER_TIMEOUT_MS)
    last_master_ms = now;
  if (req.len >= 4) ofe_status_leds.syncClock(get_u32_le(req.payload));
  if (req.len >= 6) ofe_status_leds.setBrightness(req.payload[4] ? status_led_sync_brightness(req.payload[5]) : 0);
}
#include "src/NodeCliAdapter.inc.h"

static void handle_frame(const Frame& req) {
  // Diagnostic requests never refresh link presence or output failsafes.
  if (req.cmd == ofe_node_cli::Command) { node_cli_handle(req); return; }
  if (req.dst != module_addr && req.dst != ADDR_BROADCAST) return;
  if (req.dst == ADDR_BROADCAST && req.cmd == CMD_LOCATE_SYNC) {
    if (req.src == ADDR_MASTER)
      ofe_status_leds.syncLocate(req.payload, req.len, module_addr, millis());
    return;
  }
  if (req.dst == ADDR_BROADCAST && req.cmd == CMD_LED_SYNC) {
    handle_led_sync(req);
    return;
  }
  if (req.dst == ADDR_BROADCAST) {
    switch (req.cmd) {
      case CMD_DISCOVER_MODULES:
        handle_discover(req);
        break;
      case CMD_SET_ADDRESS_UID:
        handle_set_address_uid(req);
        break;
      default:
        break;
    }
    return;
  }

  if (req.src == ADDR_MASTER) {
    last_master_ms = millis();
    fault_mask &= (uint16_t)~FAULT_MASTER_TIMEOUT;
  }

  if (ofe_handle_power_save_command(req, bus, module_addr, ofe_status_leds,
                                    false,
                                    module_eco_mode, module_light_sleep_armed)) return;

  switch (req.cmd) {
    case CMD_PING:
      send_status_response(req, STATUS_OK);
      break;

    case CMD_INFO:
      handle_info(req);
      break;

    case CMD_GET_CAPS:
      handle_caps(req);
      break;

    case CMD_GET_STATUS:
      handle_status(req);
      break;

    case CMD_GET_IO:
      handle_get_io(req);
      break;

    case CMD_GET_TELEMETRY:
      handle_telemetry(req);
      break;

    case CMD_SET_IO:
      handle_set_io(req);
      break;

    case CMD_IO_LABEL:
      handle_io_label(req);
      break;

    case CMD_IO_CONFIG:
      handle_io_config(req);
      break;

    case CMD_DESCRIPTOR_GET:
      handle_descriptor_get(req);
      break;

    case CMD_ENTITY_GET:
      handle_entity_get(req);
      break;

    case CMD_ENTITY_SET:
      handle_entity_set(req);
      break;

    case CMD_SET_LABEL:
      handle_set_label(req);
      break;

    case CMD_FILTER_CALIBRATION:
    case CMD_SET_OUTPUT:
      handle_pro_calibration(req);
      break;

    case CMD_SET_ENABLE:
      if (req.len != 1) {
        send_status_response(req, STATUS_BAD_LEN);
        break;
      }
      if (!fan_output_configured()) {
        send_status_response(req, STATUS_NOT_SUPPORTED);
        break;
      }
      set_fan_output_enabled(req.payload[0] != 0);
      // Keep the last slider value visible while the relay/PWM output is off.
      // Only the enable flag decides whether the fan actually runs.
      output_power = clamp_output_power_to_config(output_power < 10 ? manual_output_power : output_power);
      apply_output();
      send_status_response(req, STATUS_OK);
      break;

    case CMD_SET_POWER:
      if (req.len != 2) {
        send_status_response(req, STATUS_BAD_LEN);
        break;
      }
      if (!fan_output_configured()) {
        send_status_response(req, STATUS_NOT_SUPPORTED);
        break;
      }
      {
        const uint16_t requested_power = get_u16_le(req.payload);
        if (requested_power == 0) {
          // Zero remains the legacy OFF/idle sync value.
          set_fan_output_enabled(false);
          output_power = clamp_output_power_to_config(manual_output_power);
        } else if (fan_uses_pwm()) {
          output_power = clamp_output_power_to_config(requested_power);
          remember_output_power(output_power);
        } else {
          // Relay-only hardware has no variable power stage.
          output_power = 1000U;
        }
      }
      apply_output();
      send_status_response(req, STATUS_OK);
      break;

    case CMD_SET_ADDRESS:
      if (req.len != 1 || !valid_module_addr(req.payload[0])) {
        send_status_response(req, STATUS_BAD_VALUE);
        break;
      }
      {
        const uint8_t next_addr = req.payload[0];
        if (prefs.putUChar("addr", next_addr) != sizeof(uint8_t)) {
          send_status_response(req, STATUS_BUSY);
          break;
        }
        send_status_response(req, STATUS_OK);
        delay(20);
        module_addr = next_addr;
      }
      break;

    case CMD_FACTORY_RESET:
      manual_output_power = DEFAULT_OUTPUT_POWER;
      manual_output_power_dirty = false;
      manual_output_power_save_due_ms = 0;
      output_power = manual_output_power;
      filter_runtime_minutes = 0;
      filter_runtime_ms_remainder = 0;
      filter_runtime_last_ms = millis();
      filter_runtime_dirty = false;
      filter_runtime_save_due_ms = 0;
      output_off();
      prefs.clear();
      module_addr = 0x20;
      module_label[0] = 0;
      io_config_transaction_active = false;
      ofe_fanio::defaults(hw_config, true);
      fan_pwm_frequency_hz = FAN_PWM_DEFAULT_FREQUENCY_HZ;
      ofe_fanio::save(prefs, hw_config, true);
      prefs.putUInt("pwm_freq", fan_pwm_frequency_hz);
      configure_dynamic_hardware(false);
      send_status_response(req, STATUS_OK);
      break;

    case CMD_FW_BEGIN:
      handle_fw_begin(req);
      break;

    case CMD_FW_CHUNK:
      handle_fw_chunk(req);
      break;

    case CMD_FW_END:
      handle_fw_end(req);
      break;

    case CMD_FW_STATUS:
      handle_fw_status(req);
      break;

    case CMD_FW_ABORT:
      handle_fw_abort(req);
      break;

    case CMD_FW_REBOOT:
      send_status_response(req, STATUS_OK);
      delay(150);
      ESP.restart();
      break;

    default:
      send_status_response(req, STATUS_UNKNOWN_CMD);
      break;
  }
}

static void poll_rs485() {
  Frame req;
  uint8_t frames = 0;
  while (frames < 8 && bus.poll(req)) {
    { OfeRs485Task::StateGuard guard(rs485_worker); handle_frame(req); }
    ++frames;
  }
  if (frames >= 8) yield();
}

// Only the RS485 task may poll/send on the OFE bus. This also keeps the
// discovery/announce and firmware watchdog path independent of local IO.
static void rs485_housekeeping() {
  OfeRs485Task::StateGuard guard(rs485_worker);
  node_cli_stats = bus.stats();
  poll_pending_discover_response();
  poll_join_announce();
  fw_update_check_timeout();
}

void setup() {
  node_diagnostics.begin(OFE_MODULE_FW_VERSION, module_uid());
  bus.enableUidDiscovery(module_uid());
  ofe_keep_module_fw_signature();
  ofe_status_leds.begin();
  bus.setActivityCallback([]() { ofe_status_leds.pulseBusActivity(); });
  Serial.begin(115200);
  delay(300);

  RS485.begin(RS485_BAUD, SERIAL_8N1, RS485_RX_PIN, RS485_TX_PIN);
  prefs.begin("fan-output", false);
  manual_output_power = prefs.getUShort("power", DEFAULT_OUTPUT_POWER);
  manual_output_power = sanitize_output_power(manual_output_power, false);
  output_power = manual_output_power;
  module_addr = prefs.getUChar("addr", 0x20);
  if (!valid_module_addr(module_addr)) {
    module_addr = 0x20;
    prefs.putUChar("addr", module_addr);
  }
  prefs.getString("label", module_label, sizeof(module_label));
  for (uint8_t ch = 0; ch < 5; ++ch) prefs.getString(io_alias_key(ch), io_alias[ch], sizeof(io_alias[ch]));
  if (!io_alias[4][0] && io_alias[2][0]) {
    strncpy(io_alias[4], io_alias[2], sizeof(io_alias[4]) - 1);
    io_alias[4][sizeof(io_alias[4]) - 1] = 0;
    io_alias[2][0] = 0;
    prefs.putString(io_alias_key(4), io_alias[4]);
    prefs.remove(io_alias_key(2));
  }
  load_filter_calibration();
  const bool loaded_hw_config = ofe_fanio::load(prefs, hw_config, true);
  if (!loaded_hw_config) {
    if (io_alias[0][0]) ofe_fanio::copyName(hw_config.inputs[0].name, io_alias[0]);
    if (io_alias[1][0]) ofe_fanio::copyName(hw_config.inputs[1].name, io_alias[1]);
    if (io_alias[2][0]) ofe_fanio::copyName(hw_config.outputs[0].name, io_alias[2]);
    if (io_alias[3][0]) ofe_fanio::copyName(hw_config.outputs[1].name, io_alias[3]);
    if (filter_sensor_enabled && hw_config.pressure_type != ofe_fanio::PRESSURE_NONE) hw_config.filter_mode = ofe_fanio::FILTER_BOTH;
    ofe_fanio::save(prefs, hw_config, true);
  }
  manual_output_power = clamp_output_power_to_config(manual_output_power);
  output_power = manual_output_power;
  const uint32_t stored_pwm_frequency_hz = prefs.getUInt("pwm_freq", FAN_PWM_DEFAULT_FREQUENCY_HZ);
  fan_pwm_frequency_hz = fan_pwm_frequency_valid(stored_pwm_frequency_hz)
    ? (uint16_t)stored_pwm_frequency_hz
    : (uint16_t)FAN_PWM_DEFAULT_FREQUENCY_HZ;
  if (stored_pwm_frequency_hz != fan_pwm_frequency_hz) prefs.putUInt("pwm_freq", fan_pwm_frequency_hz);
  virtual_leds.begin();
  configure_dynamic_hardware(false);
  filter_runtime_last_ms = millis();

  Serial.println("Fan/IO Pro RS485 module");
  Serial.print("addr=0x");
  if (module_addr < 0x10) Serial.print('0');
  Serial.println(module_addr, HEX);
  join_announce_left = 8;
  next_join_announce_ms = millis() + join_delay_ms(join_announce_left);
  // All buses, handlers, NVS and initial state are ready before the worker starts.
  // Failed task creation automatically falls back to the original Arduino loop.
  Serial.println("[CLI] ready. Type help.\nnode> ");
  rs485_worker.start(poll_rs485, rs485_housekeeping);
}

void loop() {
  const uint32_t loop_start_us = micros();
  {
    OfeRs485Task::StateGuard guard(rs485_worker);
    if (io_config_transaction_active &&
        (uint32_t)(millis() - io_config_transaction_last_ms) > IO_CONFIG_TRANSACTION_TIMEOUT_MS) {
      io_config_transaction_active = false;
    }
    ofe_status_leds.setBusOnline(last_master_ms && (uint32_t)(millis() - last_master_ms) <= OFE_STATUS_LED_MASTER_TIMEOUT_MS);
    ofe_status_leds.setFirmwareUpdate(fw_update_active);
    ofe_status_leds.setModuleEvent(fault_mask ? ((fault_mask == FAULT_FILTER_WARN) ? OFE_LED_EVENT_WARNING : OFE_LED_EVENT_CRITICAL) : (output_enabled ? OFE_LED_EVENT_EXTRACTOR_ON : OFE_LED_EVENT_OFF));
    ofe_status_leds.tick();
    virtual_leds.allow(!fw_update_active && last_master_ms && (uint32_t)(millis()-last_master_ms)<=OUTPUT_FAILSAFE_TIMEOUT_MS);
    update_rpm();
    update_generic_inputs();
  }
  {
    OfeRs485Task::StateGuard guard(rs485_worker);
    if ((uint32_t)(millis() - last_filter_sample_ms) >= 500UL) {
      last_filter_sample_ms = millis();
      update_filter_sensor();
    }
    update_filter_runtime();
  }
  if (!rs485_worker.active()) { poll_rs485(); rs485_housekeeping(); }
  {
    OfeRs485Task::StateGuard guard(rs485_worker);
    check_output_failsafe();
  }
  {
    OfeRs485Task::StateGuard guard(rs485_worker);
    poll_output_power_save();
    record_loop_time((uint32_t)(micros() - loop_start_us));
  }
  node_cli_tick();
  delay(1);
}
