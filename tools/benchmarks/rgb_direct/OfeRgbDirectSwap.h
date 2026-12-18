#pragma once

#ifndef OFE_RGB_DIRECT_SWAP_NATIVE_TEST
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <esp_attr.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_rgb.h>
#endif

// Panel initialization and presentation stay on core 1, which also owns its ISR.
// Arming only AFTER draw_bitmap prevents an old boundary from acknowledging a swap.
class OfeRgbDirectSwap {
 public:
  esp_err_t begin(esp_lcd_panel_handle_t panel, int width, int height) {
    if (panel_ || !panel || width <= 0 || height <= 0 || xPortGetCoreID() != 1)
      return ESP_ERR_INVALID_STATE;
    ready_ = xSemaphoreCreateBinaryStatic(&storage_);
    if (!ready_) return ESP_ERR_NO_MEM;
    esp_err_t err = esp_lcd_rgb_panel_get_frame_buffer(panel, 2, &buffers_[0], &buffers_[1]);
    if (err != ESP_OK) return err;
    if (!buffers_[0] || !buffers_[1] || buffers_[0] == buffers_[1]) return ESP_ERR_INVALID_STATE;
    esp_lcd_rgb_panel_event_callbacks_t callbacks = {};
    callbacks.on_frame_buf_complete = frameComplete;
    err = esp_lcd_rgb_panel_register_event_callbacks(panel, &callbacks, this);
    if (err != ESP_OK) return err;
    width_ = width;
    height_ = height;
    active_ = buffers_[0];
    panel_ = panel;
    return ESP_OK;
  }

  void* buffer(unsigned index) const { return index < 2 ? buffers_[index] : nullptr; }
  uint32_t swaps() const { return swaps_; }
  uint32_t timeouts() const { return timeouts_; }
  uint32_t maxWaitUs() const { return max_wait_us_; }

  esp_err_t present(void* pixels) {
    if (!panel_ || failed_ || xPortGetCoreID() != 1) return ESP_ERR_INVALID_STATE;
    if (!pixels || (pixels != buffers_[0] && pixels != buffers_[1]) || pixels == active_)
      return ESP_ERR_INVALID_ARG;
    pending_ = false;
    while (xSemaphoreTake(ready_, 0) == pdTRUE) {}
    const uint32_t start = micros();
    const esp_err_t err = esp_lcd_panel_draw_bitmap(panel_, 0, 0, width_, height_, pixels);
    if (err != ESP_OK) { failed_ = true; return err; }
    pending_ = true;
    // At 16 MHz a frame is ~26 ms. Never recycle a framebuffer after a timeout.
    const bool acknowledged = xSemaphoreTake(ready_, pdMS_TO_TICKS(250)) == pdTRUE;
    pending_ = false;
    const uint32_t elapsed = micros() - start;
    if (elapsed > max_wait_us_) max_wait_us_ = elapsed;
    if (!acknowledged) {
      ++timeouts_;
      failed_ = true;
      return ESP_ERR_TIMEOUT;
    }
    active_ = pixels;
    ++swaps_;
    return ESP_OK;
  }

 private:
  static bool IRAM_ATTR frameComplete(esp_lcd_panel_handle_t,
      const esp_lcd_rgb_panel_event_data_t*, void* context) {
    auto& self = *static_cast<OfeRgbDirectSwap*>(context);
    if (!self.pending_) return false;
    self.pending_ = false;
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(self.ready_, &woken);
    return woken == pdTRUE;
  }

  StaticSemaphore_t storage_ = {};
  SemaphoreHandle_t ready_ = nullptr;
  esp_lcd_panel_handle_t panel_ = nullptr;
  void* buffers_[2] = {};
  void* active_ = nullptr;
  int width_ = 0, height_ = 0;
  volatile bool pending_ = false;
  bool failed_ = false;
  uint32_t swaps_ = 0, timeouts_ = 0, max_wait_us_ = 0;
};
