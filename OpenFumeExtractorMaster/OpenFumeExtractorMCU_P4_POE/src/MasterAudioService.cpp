#include "sdkconfig.h"
#if defined(CONFIG_IDF_TARGET_ESP32P4)
#include "MasterAudioService.h"
#include "MasterAudioSynth.h"
#include "MasterAudioQueue.h"
#include "TaskHealthDiagnostics.h"
#include <atomic>
#include <Arduino.h>
#include <driver/gpio.h>
#include <driver/i2c_master.h>
#include <driver/i2s_std.h>
#include <freertos/task.h>
#include "audio/es8311.h"

namespace ofe_audio {
namespace {
constexpr gpio_num_t AMP = GPIO_NUM_53;
std::atomic<uint32_t> settings{pack(Config{})}, revision{0};
PendingSounds pending;
std::atomic<TaskHandle_t> worker{nullptr};
std::atomic<bool> starting{false}, paused{false}, sounding{false};
std::atomic<State> hardware_state{State::Dormant};
std::atomic<int32_t> hardware_error{0};
i2c_master_bus_handle_t control_bus = nullptr;
i2c_master_dev_handle_t control_device = nullptr;
i2s_chan_handle_t output = nullptr;
es8311_handle_t codec = nullptr;
bool output_enabled = false;

void notify() { const auto task = worker.load(); if (task) xTaskNotifyGive(task); }
void amplifier(bool on) { gpio_set_level(AMP, on ? 1 : 0); }
void cleanup() {
  amplifier(false);
  if (output_enabled) { i2s_channel_disable(output); output_enabled = false; }
  if (output) { i2s_del_channel(output); output = nullptr; }
  if (codec) { es8311_delete(codec); codec = nullptr; }
  if (control_device) { i2c_master_bus_rm_device(control_device); control_device = nullptr; }
  if (control_bus) { i2c_del_master_bus(control_bus); control_bus = nullptr; }
}
esp_err_t initialize() {
  gpio_set_level(AMP, 0);
  esp_err_t result = gpio_set_direction(AMP, GPIO_MODE_OUTPUT);
  if (result != ESP_OK) return result;
  i2c_master_bus_config_t bus{};
  bus.i2c_port = I2C_NUM_1; bus.sda_io_num = GPIO_NUM_7; bus.scl_io_num = GPIO_NUM_8;
  bus.clk_source = I2C_CLK_SRC_DEFAULT; bus.glitch_ignore_cnt = 7; bus.flags.enable_internal_pullup = true;
  if ((result = i2c_new_master_bus(&bus, &control_bus)) != ESP_OK) return result;
  if ((result = i2c_master_probe(control_bus, ES8311_ADDRESS_0, 100)) != ESP_OK) return result;
  i2c_device_config_t device{};
  device.dev_addr_length = I2C_ADDR_BIT_LEN_7; device.device_address = ES8311_ADDRESS_0; device.scl_speed_hz = 100000;
  if ((result = i2c_master_bus_add_device(control_bus, &device, &control_device)) != ESP_OK) return result;
  i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  channel.dma_desc_num = 4; channel.dma_frame_num = 160; channel.auto_clear_after_cb = true;
  if ((result = i2s_new_channel(&channel, &output, nullptr)) != ESP_OK) return result;
  i2s_std_config_t format{};
  format.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE);
  format.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  format.gpio_cfg.mclk = GPIO_NUM_13; format.gpio_cfg.bclk = GPIO_NUM_12;
  format.gpio_cfg.ws = GPIO_NUM_10; format.gpio_cfg.dout = GPIO_NUM_9; format.gpio_cfg.din = I2S_GPIO_UNUSED;
  if ((result = i2s_channel_init_std_mode(output, &format)) != ESP_OK) return result;
  codec = es8311_create(control_device, ES8311_ADDRESS_0);
  if (!codec) return ESP_ERR_NO_MEM;
  const es8311_clock_config_t clock{false, false, true, int(SAMPLE_RATE * 256), int(SAMPLE_RATE)};
  if ((result = es8311_init(codec, &clock, ES8311_RESOLUTION_16, ES8311_RESOLUTION_16)) != ESP_OK) return result;
  // Playback only: no RX channel, microphone configuration or recording path.
  if ((result = es8311_voice_volume_set(codec, 80, nullptr)) != ESP_OK) return result;
  return es8311_voice_mute(codec, false);
}
esp_err_t write(const int16_t* samples, size_t frames) {
  size_t sent = 0;
  const size_t bytes = frames * 2 * sizeof(int16_t);
  const esp_err_t result = i2s_channel_write(output, samples, bytes, &sent, 50);
  return result == ESP_OK && sent != bytes ? ESP_ERR_TIMEOUT : result;
}
void task(void*) {
  ofe_task_health::registerCurrent();
  uint32_t failed_at = 0; bool failed = false;
  int16_t samples[160 * 2]{};
  for (;;) {
    const uint32_t generation = revision.load();
    const uint32_t code = pending.take();
    if (!code) { ulTaskNotifyTake(pdTRUE, portMAX_DELAY); continue; }
    if (paused.load() || (failed && uint32_t(millis() - failed_at) < 30000)) continue;
    Sound sound = Sound(code & 15);
    auto clip = customSound(sound) ? acquireClip(customSlot(sound)) : ClipLease{};
    if (customSound(sound) && !clip) {
      if (priority(code) < STARTUP_PRIORITY) continue;
      sound = Config{}.sounds[priority(code) - STARTUP_PRIORITY];
    }
    if (!output) {
      hardware_state.store(State::Starting);
      const esp_err_t result = initialize();
      if (result != ESP_OK) {
        cleanup(); hardware_error.store(result); hardware_state.store(State::Failed);
        failed_at = millis(); failed = true;
        Serial.printf("[Audio] ES8311 initialization failed: %s\n", esp_err_to_name(result));
        continue;
      }
      failed = false; hardware_error.store(0); hardware_state.store(State::Ready);
    }
    if (paused.load() || generation != revision.load()) continue;
    esp_err_t result = i2s_channel_enable(output);
    output_enabled = result == ESP_OK;
    // Replace any cancelled DMA tail with silence before enabling the amplifier.
    memset(samples, 0, sizeof(samples));
    for (unsigned i = 0; i < 6 && result == ESP_OK; ++i) result = write(samples, 160);
    if (result == ESP_OK && !paused.load() && generation == revision.load()) {
      amplifier(true); sounding.store(true);
      const uint8_t volume = uint8_t((code >> 8) & 127);
      Synth synth; synth.start(sound, volume);
      WavePlayer wave; if (clip) wave.start(clip.data(), clip.size(), volume);
      while (result == ESP_OK && !paused.load() && generation == revision.load()) {
        if (preempts(code, pending.next())) break;
        const size_t frames = clip ? wave.render(samples, 160) : synth.render(samples, 160);
        if (!frames) break;
        result = write(samples, frames);
      }
      memset(samples, 0, sizeof(samples));
      if (!paused.load() && generation == revision.load())
        for (unsigned i = 0; i < 6 && result == ESP_OK; ++i) result = write(samples, 160);
    }
    amplifier(false); sounding.store(false);
    if (output_enabled) { i2s_channel_disable(output); output_enabled = false; }
    pending.discardLower(code);
    if (result != ESP_OK) {
      cleanup(); hardware_error.store(result); hardware_state.store(State::Failed);
      failed_at = millis(); failed = true;
    }
  }
}
bool ensureWorker() {
  if (worker.load()) return true;
  bool expected = false;
  if (!starting.compare_exchange_strong(expected, true)) return false;
  TaskHandle_t handle = nullptr;
  const bool ok = xTaskCreatePinnedToCore(task, "audio", 6144, nullptr, 1, &handle, 0) == pdPASS;
  if (ok) worker.store(handle);
  else { hardware_error.store(ESP_ERR_NO_MEM); hardware_state.store(State::Failed); }
  starting.store(false); return ok;
}
bool enqueue(Sound sound, uint8_t volume, uint8_t rank) {
  if (sound == Sound::Off || sound >= Sound::Count || !volume || volume > 100 || paused.load() || !ensureWorker()) return false;
  if (rank == 1 && customSound(sound)) {
    const auto info = clipInfo(customSlot(sound));
    if (!info.bytes || info.busy) return false;
  }
  const uint32_t code = uint32_t(sound) | (uint32_t(volume) << 8) | (uint32_t(rank) << 16);
  if (!pending.push(code)) return false;
  notify(); return true;
}
} // namespace
void configure(const Config& config) {
  if (!valid(config)) return;
  settings.store(pack(config)); pending.clear(); revision.fetch_add(1); notify();
}
Config configuration() { return unpack(settings.load()); }
bool request(Event event) {
  const Config c = configuration();
  return c.enabled && event >= Event::Startup && event <= Event::Critical &&
    enqueue(c.sounds[uint8_t(event) - 1], c.volume, uint8_t(event) + 1);
}
bool preview(Sound sound, uint8_t volume) { return enqueue(sound, volume, 1); }
void suspend(bool active) {
  if (paused.exchange(active) == active) return;
  pending.clear(); revision.fetch_add(1); notify();
}
State state() { return hardware_state.load(); }
int32_t error() { return hardware_error.load(); }
bool playing() { return sounding.load(); }
} // namespace ofe_audio
#endif
