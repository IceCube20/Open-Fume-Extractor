#pragma once
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_lcd_panel_ops.h"
#include "RgbTrialDirtyRows.h"
#ifndef OFE_RGB_SYNC_PRINTF
#define OFE_RGB_SYNC_PRINTF Serial.printf
#endif
#if defined(OFE_RGB_PIPELINED_SYNC) && OFE_RGB_PIPELINED_SYNC
#if !defined(OFE_RGB_SCHEDULED_SYNC) || !OFE_RGB_SCHEDULED_SYNC
#error "Pipelined RGB trial requires scheduled and deferred synchronization"
#endif
#endif
#if defined(OFE_RGB_SCHEDULED_SYNC) && OFE_RGB_SCHEDULED_SYNC
#if !defined(OFE_RGB_DEFERRED_SYNC) || !OFE_RGB_DEFERRED_SYNC
#error "Scheduled RGB trial requires deferred damage tracking"
#endif
#include "freertos/semphr.h"
#if configSUPPORT_STATIC_ALLOCATION != 1
#error "Scheduled RGB trial requires static FreeRTOS semaphore support"
#endif
static DRAM_ATTR StaticSemaphore_t rgb_trial_wake_storage;
static DRAM_ATTR SemaphoreHandle_t rgb_trial_wake = nullptr;
#endif
#if defined(OFE_RGB_DEFERRED_SYNC) && OFE_RGB_DEFERRED_SYNC
#include "esp_heap_caps.h"
#include "RgbTrialDeferredRows.h"
#endif

// Only this small ISR state must be internal, not in the PSRAM framebuffers.
struct RgbTrialFrameEvents {
  portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
  uint32_t completed = 0;
};
static DRAM_ATTR RgbTrialFrameEvents rgb_trial_events;

static bool IRAM_ATTR rgb_trial_frame_complete(
    esp_lcd_panel_handle_t, const esp_lcd_rgb_panel_event_data_t*, void*) {
  portENTER_CRITICAL_ISR(&rgb_trial_events.mux);
  ++rgb_trial_events.completed;
  portEXIT_CRITICAL_ISR(&rgb_trial_events.mux);
#if defined(OFE_RGB_SCHEDULED_SYNC) && OFE_RGB_SCHEDULED_SYNC
  BaseType_t woken = pdFALSE;
  if (rgb_trial_wake) xSemaphoreGiveFromISR(rgb_trial_wake, &woken);
  return woken == pdTRUE;
#else
  return false;
#endif
}

static uint32_t rgb_trial_completed() {
  portENTER_CRITICAL(&rgb_trial_events.mux);
  const uint32_t value = rgb_trial_events.completed;
  portEXIT_CRITICAL(&rgb_trial_events.mux);
  return value;
}

class RgbTrialPageFlip {
 public:
  RgbTrialPageFlip() = default;
  RgbTrialPageFlip(const RgbTrialPageFlip&) = delete;
  RgbTrialPageFlip& operator=(const RgbTrialPageFlip&) = delete;
  ~RgbTrialPageFlip() {
#if defined(OFE_RGB_DEFERRED_SYNC) && OFE_RGB_DEFERRED_SYNC
    heap_caps_free(storage_);
#endif
  }
  bool attach(esp_lcd_panel_handle_t panel) {
#if defined(OFE_RGB_SCHEDULED_SYNC) && OFE_RGB_SCHEDULED_SYNC
    if (!rgb_trial_wake) rgb_trial_wake = xSemaphoreCreateBinaryStatic(&rgb_trial_wake_storage);
    if (!rgb_trial_wake) { OFE_RGB_SYNC_PRINTF("RGB SYNC: static wake semaphore failed\n"); return false; }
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
    callbacks.on_frame_buf_complete = rgb_trial_frame_complete;
    return esp_lcd_rgb_panel_register_event_callbacks(panel, &callbacks, nullptr) == ESP_OK;
  }
  void begin(void* front) { front_ = static_cast<uint16_t*>(front); }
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
      const uint32_t start = micros();
      while (rgb_trial_completed() == queued_epoch_) {
        const TickType_t elapsed = xTaskGetTickCount() - queued_tick_;
        if (elapsed >= pdMS_TO_TICKS(150))
          return fail(back, "deferred frame-boundary timeout", ESP_ERR_TIMEOUT);
        xSemaphoreTake(rgb_trial_wake, pdMS_TO_TICKS(150) - elapsed);
      }
      const uint32_t waited = micros() - start;
      wait_us_ += waited;
      blocked_wait_us_ += waited;
      uint16_t* released = front_;
      front_ = back;
      back = released;
      queued_ = false;
      ++flips_;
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

  bool present(esp_lcd_panel_handle_t panel, uint16_t*& back) {
    if (!back || !front_) return false;
#if defined(OFE_RGB_PIPELINED_SYNC) && OFE_RGB_PIPELINED_SYNC
    if (!acquire(back)) return false;
#endif
#if defined(OFE_RGB_DEFERRED_SYNC) && OFE_RGB_DEFERRED_SYNC
    // The front remains immutable throughout this repair; the new frame covers
    // its fresh tiles, so only old changes outside those tiles need copying.
    repair(back);
#endif
    const uint32_t start = micros();
    const esp_err_t error = esp_lcd_panel_draw_bitmap(
        panel, 0, 0, DISPLAY_RGB_WIDTH, DISPLAY_RGB_HEIGHT, back);
    if (error != ESP_OK) return fail(back, "submit", error);

    // Reviewed IDF 2f7dcd862a (S3) / b774170ff46 (P4): the bounce callback runs
    // AFTER bb_fb_index selects cur_fb_index. Snapshot AFTER submission, then
    // wait for a later callback. Never recycle based on an older event/VSYNC.
    const uint32_t before = rgb_trial_completed();
    const TickType_t deadline_start = xTaskGetTickCount();
#if defined(OFE_RGB_SCHEDULED_SYNC) && OFE_RGB_SCHEDULED_SYNC
    // This touches only task-owned metadata, not either framebuffer. Complete
    // it during scanout latency. Snapshot the epoch BEFORE this work so an IRQ
    // during bookkeeping already satisfies the ownership handoff below.
    finishDeferred();
#if defined(OFE_RGB_PIPELINED_SYNC) && OFE_RGB_PIPELINED_SYNC
    if (pipelined_) {
      queued_epoch_ = before;
      queued_tick_ = deadline_start;
      queued_ = true;
      submit_us_ += micros() - start;
      return true;
    }
#endif
    const uint32_t blocking_start = micros();
#endif
    while (rgb_trial_completed() == before) {
      const TickType_t elapsed = xTaskGetTickCount() - deadline_start;
      if (elapsed >= pdMS_TO_TICKS(150))
        return fail(back, "frame-boundary timeout", ESP_ERR_TIMEOUT);
#if defined(OFE_RGB_SCHEDULED_SYNC) && OFE_RGB_SCHEDULED_SYNC
      // The semaphore is only a wake hint. A stale queued signal must never
      // release a framebuffer: always recheck the protected completion epoch.
      xSemaphoreTake(rgb_trial_wake, pdMS_TO_TICKS(150) - elapsed);
#else
      vTaskDelay(1);
#endif
    }
#if defined(OFE_RGB_SCHEDULED_SYNC) && OFE_RGB_SCHEDULED_SYNC
    blocked_wait_us_ += micros() - blocking_start;
#endif
    wait_us_ += micros() - start;

    // The old framebuffer is no longer read by the bounce ISR. Bring only its
    // changed row spans up to date before using it as next frame's draw target.
#if defined(OFE_RGB_DEFERRED_SYNC) && OFE_RGB_DEFERRED_SYNC
#if !defined(OFE_RGB_SCHEDULED_SYNC) || !OFE_RGB_SCHEDULED_SYNC
    finishDeferred();
#endif
#else
    const uint32_t copy_start = micros();
    mirror_bytes_ += dirty_.copy(front_, back);
    mirror_us_ += micros() - copy_start;
#endif
    uint16_t* released = front_;
    front_ = back;
    back = released;
#if !defined(OFE_RGB_DEFERRED_SYNC) || !OFE_RGB_DEFERRED_SYNC
    dirty_.clear();
#endif
    ++flips_;
    return true;
  }

  void report() const {
    OFE_RGB_SYNC_PRINTF("RGB SYNC: flips=%lu failures=%lu wait avg=%.2f ms mirror avg=%.2f ms %.1f KiB/frame\n",
                  (unsigned long)flips_, (unsigned long)failures_,
                  flips_ ? wait_us_ / (1000.0 * flips_) : 0.0,
                  flips_ ? mirror_us_ / (1000.0 * flips_) : 0.0,
                  flips_ ? mirror_bytes_ / (1024.0 * flips_) : 0.0);
#if defined(OFE_RGB_DEFERRED_SYNC) && OFE_RGB_DEFERRED_SYNC
    OFE_RGB_SYNC_PRINTF("RGB DEFERRED: skipped=%.1f KiB/frame bookkeeping=%.2f ms/frame; benchmark-window counters\n",
                  flips_ ? skipped_bytes_ / (1024.0 * flips_) : 0.0,
                  flips_ ? bookkeeping_us_ / (1000.0 * flips_) : 0.0);
#endif
#if defined(OFE_RGB_SCHEDULED_SYNC) && OFE_RGB_SCHEDULED_SYNC
    OFE_RGB_SYNC_PRINTF("RGB SCHEDULE: IRQ wake | blocked avg=%.2f ms/frame | bookkeeping overlaps submit-to-ack wait\n",
                  flips_ ? blocked_wait_us_ / (1000.0 * flips_) : 0.0);
#endif
#if defined(OFE_RGB_PIPELINED_SYNC) && OFE_RGB_PIPELINED_SYNC
    OFE_RGB_SYNC_PRINTF("RGB PIPELINE: mode=%s queued=%u submit CPU=%.2f ms/frame; overlap-mode wait counts acquisition blocking only, not queue latency\n",
                  pipelined_ ? "overlap" : "sync", (unsigned)queued_,
                  flips_ ? submit_us_ / (1000.0 * flips_) : 0.0);
#endif
  }
  void resetStatistics() {
    flips_ = 0;
    wait_us_ = mirror_us_ = mirror_bytes_ = 0;
#if defined(OFE_RGB_DEFERRED_SYNC) && OFE_RGB_DEFERRED_SYNC
    skipped_bytes_ = bookkeeping_us_ = 0;
#endif
#if defined(OFE_RGB_SCHEDULED_SYNC) && OFE_RGB_SCHEDULED_SYNC
    blocked_wait_us_ = 0;
#endif
#if defined(OFE_RGB_PIPELINED_SYNC) && OFE_RGB_PIPELINED_SYNC
    submit_us_ = 0;
#endif
    // Preserve failure count and pending damage/ownership across benchmark runs.
  }
 private:
#if defined(OFE_RGB_DEFERRED_SYNC) && OFE_RGB_DEFERRED_SYNC
  void finishDeferred() {
    const uint32_t start = micros();
    deferred_.finish();
    bookkeeping_us_ += micros() - start;
  }
  void repair(uint16_t* back) {
    const uint32_t start = micros();
    const auto stats = deferred_.repair(back, front_);
    mirror_us_ += micros() - start;
    mirror_bytes_ += stats.copied;
    skipped_bytes_ += stats.skipped;
  }
  using DeferredRows = RgbTrialDeferredRows<DISPLAY_RGB_WIDTH, DISPLAY_RGB_HEIGHT>;
  typename DeferredRows::Storage* storage_ = nullptr;
  DeferredRows deferred_;
  uint64_t skipped_bytes_ = 0, bookkeeping_us_ = 0;
#else
  RgbTrialDirtyRows<DISPLAY_RGB_WIDTH, DISPLAY_RGB_HEIGHT> dirty_;
#endif
  bool fail(uint16_t*& back, const char* reason, esp_err_t error) {
    ++failures_;
    // Do not continue writing into a buffer with uncertain scan ownership.
    back = nullptr;
#if defined(OFE_RGB_PIPELINED_SYNC) && OFE_RGB_PIPELINED_SYNC
    queued_ = false;
#endif
    OFE_RGB_SYNC_PRINTF("RGB SYNC STOP: %s 0x%X; reboot or restore previous firmware\n", reason, (unsigned)error);
    return false;
  }
  uint16_t* front_ = nullptr;
  uint32_t flips_ = 0, failures_ = 0;
  uint64_t wait_us_ = 0, mirror_us_ = 0, mirror_bytes_ = 0;
#if defined(OFE_RGB_SCHEDULED_SYNC) && OFE_RGB_SCHEDULED_SYNC
  uint64_t blocked_wait_us_ = 0;
#endif
#if defined(OFE_RGB_PIPELINED_SYNC) && OFE_RGB_PIPELINED_SYNC
  bool pipelined_ = true, queued_ = false;
  uint32_t queued_epoch_ = 0;
  TickType_t queued_tick_ = 0;
  uint64_t submit_us_ = 0;
#endif
};
