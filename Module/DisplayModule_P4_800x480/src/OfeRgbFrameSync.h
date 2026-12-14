#pragma once
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_lcd_panel_ops.h"
#include "OfeRgbDirtyRows.h"
#ifndef OFE_RGB_SYNC_PRINTF
#define OFE_RGB_SYNC_PRINTF Serial.printf
#endif
#if defined(OFE_RGB_PIPELINED_SYNC) && OFE_RGB_PIPELINED_SYNC
#if !defined(OFE_RGB_SCHEDULED_SYNC) || !OFE_RGB_SCHEDULED_SYNC
#error "Pipelined RGB renderer requires scheduled and deferred synchronization"
#endif
#endif
#if defined(OFE_RGB_SCHEDULED_SYNC) && OFE_RGB_SCHEDULED_SYNC
#if !defined(OFE_RGB_DEFERRED_SYNC) || !OFE_RGB_DEFERRED_SYNC
#error "Scheduled RGB renderer requires deferred damage tracking"
#endif
#include "freertos/semphr.h"
#if configSUPPORT_STATIC_ALLOCATION != 1
#error "Scheduled RGB renderer requires static FreeRTOS semaphore support"
#endif
static DRAM_ATTR StaticSemaphore_t ofe_rgb_wake_storage;
static DRAM_ATTR SemaphoreHandle_t ofe_rgb_wake = nullptr;
#endif
#if defined(OFE_RGB_DEFERRED_SYNC) && OFE_RGB_DEFERRED_SYNC
#include "esp_heap_caps.h"
#include "OfeRgbDeferredRows.h"
#endif

// Only this small ISR state must be internal, not in the PSRAM framebuffers.
struct OfeRgbFrameEvents {
  portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
  uint32_t completed = 0;
};
static DRAM_ATTR OfeRgbFrameEvents ofe_rgb_events;

static bool IRAM_ATTR ofe_rgb_frame_complete(
    esp_lcd_panel_handle_t, const esp_lcd_rgb_panel_event_data_t*, void*) {
  portENTER_CRITICAL_ISR(&ofe_rgb_events.mux);
  ++ofe_rgb_events.completed;
  portEXIT_CRITICAL_ISR(&ofe_rgb_events.mux);
#if defined(OFE_RGB_SCHEDULED_SYNC) && OFE_RGB_SCHEDULED_SYNC
  BaseType_t woken = pdFALSE;
  if (ofe_rgb_wake) xSemaphoreGiveFromISR(ofe_rgb_wake, &woken);
  return woken == pdTRUE;
#else
  return false;
#endif
}

static uint32_t ofe_rgb_completed() {
  portENTER_CRITICAL(&ofe_rgb_events.mux);
  const uint32_t value = ofe_rgb_events.completed;
  portEXIT_CRITICAL(&ofe_rgb_events.mux);
  return value;
}

class OfeRgbFrameSync {
 public:
  OfeRgbFrameSync() = default;
  OfeRgbFrameSync(const OfeRgbFrameSync&) = delete;
  OfeRgbFrameSync& operator=(const OfeRgbFrameSync&) = delete;
  ~OfeRgbFrameSync() {
#if defined(OFE_RGB_DEFERRED_SYNC) && OFE_RGB_DEFERRED_SYNC
    heap_caps_free(storage_);
#endif
  }
  bool attach(esp_lcd_panel_handle_t panel) {
#if defined(OFE_RGB_SCHEDULED_SYNC) && OFE_RGB_SCHEDULED_SYNC
    if (!ofe_rgb_wake) ofe_rgb_wake = xSemaphoreCreateBinaryStatic(&ofe_rgb_wake_storage);
    if (!ofe_rgb_wake) { OFE_RGB_SYNC_PRINTF("RGB SYNC: static wake semaphore failed\n"); return false; }
#endif
#if defined(OFE_RGB_DEFERRED_SYNC) && OFE_RGB_DEFERRED_SYNC
    if (!storage_) {
      storage_ = static_cast<typename DeferredRows::Storage*>(
          heap_caps_malloc(sizeof(typename DeferredRows::Storage), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
      if (!storage_) { OFE_RGB_SYNC_PRINTF("RGB SYNC: deferred PSRAM allocation failed\n"); return false; }
      deferred_.begin(storage_);
      OFE_RGB_SYNC_PRINTF("RGB SYNC: deferred damage map %u bytes in PSRAM\n", (unsigned)sizeof(*storage_));
    }
#endif
    esp_lcd_rgb_panel_event_callbacks_t callbacks = {};
    callbacks.on_frame_buf_complete = ofe_rgb_frame_complete;
    return esp_lcd_rgb_panel_register_event_callbacks(panel, &callbacks, nullptr) == ESP_OK;
  }
  void begin(void* front) { front_ = static_cast<uint16_t*>(front); }
  uint16_t* frontBuffer() const { return front_; }
  void damage(int x, int y, int w, int h) {
#if defined(OFE_RGB_DEFERRED_SYNC) && OFE_RGB_DEFERRED_SYNC
    deferred_.add(x, y, w, h);
#else
    dirty_.add(x, y, w, h);
#endif
  }

  void directDraw(uint16_t*& back) {
#if defined(OFE_RGB_PIPELINED_SYNC) && OFE_RGB_PIPELINED_SYNC
    if (!acquire(back)) return;
#endif
#if defined(OFE_RGB_DEFERRED_SYNC) && OFE_RGB_DEFERRED_SYNC
    // GFX calls can draw transparent glyphs or claim a full flush after only a
    // few pixels. Repair their base image BEFORE drawing, not after full damage.
    if (back && front_ && deferred_.pending()) repair(back);
#else
    (void)back;
#endif
  }

  // Every framebuffer-write entry point must call this before using back.
  // LVGL may render into its independent SRAM tile while a submitted frame is
  // immutable, but may not copy that tile into either PSRAM buffer yet.
  bool acquire(uint16_t*& back) {
    if (!back || !front_) return false;
#if defined(OFE_RGB_PIPELINED_SYNC) && OFE_RGB_PIPELINED_SYNC
    if (queued_) {

      while (ofe_rgb_completed() == queued_epoch_) {
        const TickType_t elapsed = xTaskGetTickCount() - queued_tick_;
        if (elapsed >= pdMS_TO_TICKS(150))
          return fail(back, "deferred frame-boundary timeout", ESP_ERR_TIMEOUT);
        xSemaphoreTake(ofe_rgb_wake, pdMS_TO_TICKS(150) - elapsed);
      }

      uint16_t* released = front_;
      front_ = back;
      back = released;
      queued_ = false;
    }
#endif
    return true;
  }

#if defined(OFE_RGB_PIPELINED_SYNC) && OFE_RGB_PIPELINED_SYNC
  bool setPipelined(bool enabled, uint16_t*& back) {
    if (!acquire(back)) return false;
    pipelined_ = enabled;
    return true;
  }
  bool pipelined() const { return pipelined_; }
  bool queued() const { return queued_; }
#endif

  bool present(esp_lcd_panel_handle_t panel, uint16_t*& back, bool copyReleased = true) {
    if (!back || !front_) return false;
#if defined(OFE_RGB_PIPELINED_SYNC) && OFE_RGB_PIPELINED_SYNC
    if (!acquire(back)) return false;
#endif
#if defined(OFE_RGB_DEFERRED_SYNC) && OFE_RGB_DEFERRED_SYNC
    // The front remains immutable throughout this repair; the new frame covers
    // its fresh tiles, so only old changes outside those tiles need copying.
    if (copyReleased) repair(back);
#endif

    const esp_err_t error = esp_lcd_panel_draw_bitmap(
        panel, 0, 0, DISPLAY_RGB_WIDTH, DISPLAY_RGB_HEIGHT, back);
    if (error != ESP_OK) return fail(back, "submit", error);

    // Reviewed IDF 2f7dcd862a (S3) / b774170ff46 (P4): the bounce callback runs
    // AFTER bb_fb_index selects cur_fb_index. Snapshot AFTER submission, then
    // wait for a later callback. Never recycle based on an older event/VSYNC.
    const uint32_t before = ofe_rgb_completed();
    const TickType_t deadline_start = xTaskGetTickCount();
#if defined(OFE_RGB_SCHEDULED_SYNC) && OFE_RGB_SCHEDULED_SYNC
    // This touches only task-owned metadata, not either framebuffer. Complete
    // it during scanout latency. Snapshot the epoch BEFORE this work so an IRQ
    // during bookkeeping already satisfies the ownership handoff below.
    if (copyReleased) finishDeferred();
#if defined(OFE_RGB_PIPELINED_SYNC) && OFE_RGB_PIPELINED_SYNC
    if (copyReleased && pipelined_) {
      queued_epoch_ = before;
      queued_tick_ = deadline_start;
      queued_ = true;
      return true;
    }
#endif

#endif
    while (ofe_rgb_completed() == before) {
      const TickType_t elapsed = xTaskGetTickCount() - deadline_start;
      if (elapsed >= pdMS_TO_TICKS(150))
        return fail(back, "frame-boundary timeout", ESP_ERR_TIMEOUT);
#if defined(OFE_RGB_SCHEDULED_SYNC) && OFE_RGB_SCHEDULED_SYNC
      // The semaphore is only a wake hint. A stale queued signal must never
      // release a framebuffer: always recheck the protected completion epoch.
      xSemaphoreTake(ofe_rgb_wake, pdMS_TO_TICKS(150) - elapsed);
#else
      vTaskDelay(1);
#endif
    }

    // The old framebuffer is no longer read by the bounce ISR. Bring only its
    // changed row spans up to date before using it as next frame's draw target.
#if defined(OFE_RGB_DEFERRED_SYNC) && OFE_RGB_DEFERRED_SYNC
#if !defined(OFE_RGB_SCHEDULED_SYNC) || !OFE_RGB_SCHEDULED_SYNC
    if (copyReleased) finishDeferred();
#endif
#else

    // Native FULL redraws all pixels; native DIRECT lets LVGL sync damage.
    if (copyReleased) dirty_.copy(front_, back);
#endif
    uint16_t* released = front_;
    front_ = back;
    back = released;
#if !defined(OFE_RGB_DEFERRED_SYNC) || !OFE_RGB_DEFERRED_SYNC
    dirty_.clear();
#endif
    return true;
  }

 private:
#if defined(OFE_RGB_DEFERRED_SYNC) && OFE_RGB_DEFERRED_SYNC
  void finishDeferred() {

    deferred_.finish();
  }
  void repair(uint16_t* back) {

    deferred_.repair(back, front_);
  }
  using DeferredRows = OfeRgbDeferredRows<DISPLAY_RGB_WIDTH, DISPLAY_RGB_HEIGHT>;
  typename DeferredRows::Storage* storage_ = nullptr;
  DeferredRows deferred_;
#else
  OfeRgbDirtyRows<DISPLAY_RGB_WIDTH, DISPLAY_RGB_HEIGHT> dirty_;
#endif
  bool fail(uint16_t*& back, const char* reason, esp_err_t error) {
    // Do not continue writing into a buffer with uncertain scan ownership.
    back = nullptr;
#if defined(OFE_RGB_PIPELINED_SYNC) && OFE_RGB_PIPELINED_SYNC
    queued_ = false;
#endif
    OFE_RGB_SYNC_PRINTF("RGB SYNC STOP: %s 0x%X; reboot or restore previous firmware\n", reason, (unsigned)error);
    return false;
  }
  uint16_t* front_ = nullptr;
#if defined(OFE_RGB_PIPELINED_SYNC) && OFE_RGB_PIPELINED_SYNC
  bool pipelined_ = true, queued_ = false;
  uint32_t queued_epoch_ = 0;
  TickType_t queued_tick_ = 0;
#endif
};
