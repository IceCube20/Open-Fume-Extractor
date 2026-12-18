// Generated from the stable OFE drawing implementation and verified ELECROW timings.
#pragma once
static void debug_printf(const char* fmt, ...);
#define OFE_RGB_SYNC_PRINTF debug_printf
#include "OfeRgbFrameSync.h"
#include "OfeRgbTripleOwnership.h"
class OfeP4RgbDisplay : public Arduino_GFX {
public:
  OfeP4RgbDisplay(int16_t w, int16_t h, uint8_t rotation, bool triple = false)
      : Arduino_GFX(w, h), triple_requested_(triple) {
    setRotation(rotation);
  }

  bool begin(int32_t speed = GFX_NOT_DEFINED) override {
    (void)speed;
    if (panel_) return framebuffer_ != nullptr;

    // Synchronized double-buffer topology (PARTIAL + explicit handoff):
    //   two full RGB565 framebuffers in PSRAM
    //   + two small DMA bounce buffers in internal SRAM
    // LVGL itself keeps its tile/draw buffer in internal SRAM as well.
    // Each completed LVGL refresh is submitted once; dirty spans synchronize the released buffer.
    esp_lcd_rgb_panel_config_t panel_config = {
      .clk_src = LCD_CLK_SRC_DEFAULT,
      .timings = {
        .pclk_hz = DISPLAY_RGB_PCLK_HZ,
        .h_res = DISPLAY_RGB_WIDTH,
        .v_res = DISPLAY_RGB_HEIGHT,
        .hsync_pulse_width = 4,
        .hsync_back_porch = 8,
        .hsync_front_porch = 8,
        .vsync_pulse_width = 4,
        .vsync_back_porch = 16,
        .vsync_front_porch = 16,
        .flags = {
          // Match ELECROW's bundled BusRGB defaults.
          .hsync_idle_low = 0,
          .vsync_idle_low = 0,
          .de_idle_high = 0,
          .pclk_active_neg = 1,
          .pclk_idle_high = 1,
        },
      },
      .data_width = 16,
      .bits_per_pixel = 16,
      .num_fbs = static_cast<uint8_t>(triple_requested_ ? 3 : 2),
      .bounce_buffer_size_px = DISPLAY_RGB_WIDTH * DISPLAY_RGB_BOUNCE_BUFFER_LINES,
      .sram_trans_align = 8,
      .psram_trans_align = 64,
      .hsync_gpio_num = ofe_p4::hsync,
      .vsync_gpio_num = ofe_p4::vsync,
      .de_gpio_num = ofe_p4::de,
      .pclk_gpio_num = ofe_p4::pclk,
      .disp_gpio_num = GPIO_NUM_NC,
      .data_gpio_nums = {0},
      .flags = {
        .disp_active_low = true,
        .refresh_on_demand = false,
        .fb_in_psram = true,
        .double_fb = false,
        .no_fb = false,
        // Keep false: LVGL/CPU writes into the PSRAM framebuffer while the
        // bounce-buffer ISR reads it. Invalidating those cache lines can lose
        // a concurrent write on the other core.
        .bb_invalidate_cache = false,
      },
    };

    // Match Arduino_ESP32RGBPanel's RGB565 bit order for this board.
    const auto& data_pins = ofe_p4::rgb_pins;
    for (uint8_t i = 0; i < 16; ++i) panel_config.data_gpio_nums[i] = data_pins[i];

    esp_err_t err = esp_lcd_new_rgb_panel(&panel_config, &panel_);
    if (err != ESP_OK) {
      Serial.printf("esp_lcd_new_rgb_panel failed: 0x%X (bounce=%u lines)\n",
                    (unsigned)err, (unsigned)DISPLAY_RGB_BOUNCE_BUFFER_LINES);
      panel_ = nullptr;
      return false;
    }

    err = esp_lcd_panel_reset(panel_);
    if (err != ESP_OK) {
      Serial.printf("esp_lcd_panel_reset failed: 0x%X\n", (unsigned)err);
      return false;
    }
    if (!sync_.attach(panel_)) return false;
    err = esp_lcd_panel_init(panel_);
    if (err != ESP_OK) {
      Serial.printf("esp_lcd_panel_init failed: 0x%X\n", (unsigned)err);
      return false;
    }

    void* fb0 = nullptr;
    void* fb1 = nullptr;
    void* fb2 = nullptr;
    err = triple_requested_ ? esp_lcd_rgb_panel_get_frame_buffer(panel_, 3, &fb0, &fb1, &fb2, static_cast<void**>(nullptr))
                            : esp_lcd_rgb_panel_get_frame_buffer(panel_, 2, &fb0, &fb1);
    if (err != ESP_OK || !fb0 || !fb1 || (triple_requested_ && (!fb2 || fb2 == fb0 || fb2 == fb1))) {
      Serial.printf("RGB framebuffer lookup failed: 0x%X fb=%p\n", (unsigned)err, fb0);
      return false;
    }

    third_framebuffer_ = static_cast<uint8_t*>(fb2);
    sync_.begin(fb0);
    framebuffer_ = static_cast<uint16_t*>(fb1);
    framebuffer_bytes_ = (size_t)DISPLAY_RGB_WIDTH * (size_t)DISPLAY_RGB_HEIGHT * sizeof(uint16_t);
    Serial.printf("RGB panel: SYNC %s PSRAM framebuffer=%p (%u bytes), bounce=%u lines (%u bytes internal total)\n",
                  triple_requested_ ? "triple" : "double", framebuffer_, (unsigned)framebuffer_bytes_,
                  (unsigned)DISPLAY_RGB_BOUNCE_BUFFER_LINES,
                  (unsigned)(2U * DISPLAY_RGB_WIDTH * DISPLAY_RGB_BOUNCE_BUFFER_LINES * sizeof(uint16_t)));
    return true;
  }

  void writePixelPreclipped(int16_t x, int16_t y, uint16_t color) override {
    if (native_owned_) return;
    if (!framebuffer_) return;
    sync_.directDraw(framebuffer_);
    if (!framebuffer_) return;
    mapPoint(x, y);
    if ((uint16_t)x >= DISPLAY_RGB_WIDTH || (uint16_t)y >= DISPLAY_RGB_HEIGHT) return;
    uint16_t* dst = framebuffer_ + ((int32_t)y * DISPLAY_RGB_WIDTH) + x;
    *dst = color;
    writeBack(dst, sizeof(uint16_t));
  }

  void writeFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) override {
    writeFillRectPreclipped(x, y, w, 1, color);
  }

  void writeFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) override {
    writeFillRectPreclipped(x, y, 1, h, color);
  }

  void writeFillRectPreclipped(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) override {
    if (native_owned_) return;
    if (!framebuffer_ || w <= 0 || h <= 0) return;
    sync_.directDraw(framebuffer_);
    if (!framebuffer_) return;

    if (_rotation == 2) {
      x = DISPLAY_RGB_WIDTH - x - w;
      y = DISPLAY_RGB_HEIGHT - y - h;
    }

    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x >= DISPLAY_RGB_WIDTH || y >= DISPLAY_RGB_HEIGHT || w <= 0 || h <= 0) return;
    if (x + w > DISPLAY_RGB_WIDTH) w = DISPLAY_RGB_WIDTH - x;
    if (y + h > DISPLAY_RGB_HEIGHT) h = DISPLAY_RGB_HEIGHT - y;

    uint16_t* first = framebuffer_ + ((int32_t)y * DISPLAY_RGB_WIDTH) + x;
    uint16_t* row = first;
    for (int16_t j = 0; j < h; ++j) {
      for (int16_t i = 0; i < w; ++i) row[i] = color;
      row += DISPLAY_RGB_WIDTH;
    }

    // One cache writeback per rectangle instead of one esp_lcd draw call per row.
    const size_t span_pixels = (size_t)(h - 1) * DISPLAY_RGB_WIDTH + (size_t)w;
    writeBack(first, span_pixels * sizeof(uint16_t));
  }

  void draw16bitRGBBitmap(int16_t x, int16_t y, const uint16_t bitmap[], int16_t w, int16_t h) override {
    draw16bitRGBBitmapCopy(x, y, bitmap, w, h);
  }

  void draw16bitRGBBitmap(int16_t x, int16_t y, uint16_t* bitmap, int16_t w, int16_t h) override {
    draw16bitRGBBitmapCopy(x, y, bitmap, w, h);
  }

  void flush(bool force_flush = false) override {
    if (native_owned_) return;
    if (framebuffer_ && force_flush) {
      sync_.directDraw(framebuffer_);
      if (!framebuffer_) return;
      sync_.damage(0, 0, DISPLAY_RGB_WIDTH, DISPLAY_RGB_HEIGHT);
      sync_.present(panel_, framebuffer_);
    }
  }
  void syncTile(int x, int y, int w, int h, bool last) {
    if (native_owned_) return;
    sync_.damage(x, y, w, h);
    if (last) sync_.present(panel_, framebuffer_);
  }
  bool syncDrain() { return triple_.active() ? waitNativeTriple() : sync_.acquire(framebuffer_); }

  bool waitNativeTriple() {
    if (!triple_.active()) return false;
    for (;;) {
      if (triple_.retire(ofe_rgb_completed())) return true;
      if (!triple_.pending()) return false;
      const TickType_t elapsed = xTaskGetTickCount() - triple_.tick();
      const TickType_t limit = pdMS_TO_TICKS(150);
      if (elapsed >= limit) return triple_.fail();
      // Same ISR/epoch as the proven double path. Semaphore is only a wake hint.
      xSemaphoreTake(ofe_rgb_wake, limit - elapsed);
    }
  }

  // Called after the final Arduino_GFX boot marker. LVGL buffer 1 must be
  // the released (non-scanned) buffer, not necessarily IDF fb0.
  bool nativeBuffers(uint8_t*& first, uint8_t*& second, uint8_t*& third) {
    if (!sync_.acquire(framebuffer_)) return false;
    sync_.directDraw(framebuffer_); // finish/repair the last boot marker
    auto* front = sync_.frontBuffer();
    if (!front || !framebuffer_ || front == framebuffer_ ||
        (reinterpret_cast<uintptr_t>(front) % OFE_P4_DRAW_ALIGNMENT) ||
        (reinterpret_cast<uintptr_t>(framebuffer_) % OFE_P4_DRAW_ALIGNMENT) ||
        (framebuffer_bytes_ % OFE_P4_DRAW_ALIGNMENT)) return false;
    first = reinterpret_cast<uint8_t*>(framebuffer_);
    second = reinterpret_cast<uint8_t*>(front);
    third = nullptr;
    if (triple_requested_) {
      if (!third_framebuffer_ ||
          reinterpret_cast<uintptr_t>(third_framebuffer_) % OFE_P4_DRAW_ALIGNMENT ||
          !triple_.begin(first, third_framebuffer_, second)) return false;
      // Order: free A, free C, scanned B. LVGL rotates 1 -> 2 -> 3.
      // Start both free buffers with the repaired boot image, while backlight is off.
      memcpy(third_framebuffer_, first, framebuffer_bytes_);
      third = second;
      second = third_framebuffer_;
    }
    native_owned_ = true;
    return true;
  }
  bool nativeBackIs(const uint8_t* pixels) const {
    return native_owned_ && (triple_.active() ? triple_.canDraw(pixels) :
      (framebuffer_ && pixels == reinterpret_cast<const uint8_t*>(framebuffer_)));
  }
  bool presentNative(const uint8_t* pixels) {
    if (!nativeBackIs(pixels)) return false;
    if (triple_.active()) {
      // LVGL's flush-wait callback retires the previous submission before
      // calling this flush. Never replace IDF cur_fb_index while queued.
      if (!triple_.canSubmit(pixels)) return triple_.fail();
      const esp_err_t error = esp_lcd_panel_draw_bitmap(panel_, 0, 0,
          DISPLAY_RGB_WIDTH, DISPLAY_RGB_HEIGHT, pixels);
      if (error != ESP_OK) return triple_.fail();
      // Snapshot AFTER submit, as in OfeRgbFrameSync. A pre-submit IRQ cannot
      // release the old front; an IRQ during submit may cost one extra scan.
      const uint32_t epoch = ofe_rgb_completed();
      return triple_.submitted(const_cast<uint8_t*>(pixels), epoch, xTaskGetTickCount());
    }
    // Do not sync the released buffer here: LVGL DIRECT owns area sync;
    // FULL redraws the entire next buffer, including the background.
    return sync_.present(panel_, framebuffer_, false);
  }

  bool requestDmaResync() {
    if (!panel_) return false;
    // esp_lcd schedules the actual DMA restart for the next VSYNC, so the
    // raster is repaired without an asynchronous mid-frame restart.
    const esp_err_t err = esp_lcd_rgb_panel_restart(panel_);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
      Serial.printf("RGB DMA resync request failed: 0x%X\n", (unsigned)err);
    }
    return err == ESP_OK;
  }

  uint16_t* getFramebuffer() {
    if (native_owned_) return nullptr;
    sync_.acquire(framebuffer_);
    return framebuffer_;
  }

#if defined(CONFIG_IDF_TARGET_ESP32S3)
  esp_err_t requestDiagnosticClock(uint32_t hz) {
    if (!panel_) return ESP_ERR_INVALID_STATE;
    return esp_lcd_rgb_panel_set_pclk(panel_, hz);
  }
#endif

private:
  static void writeBack(const void* addr, size_t bytes) {
    (void)addr;
    (void)bytes;
    // IMPORTANT: no explicit PSRAM framebuffer cache writeback in bounce-buffer mode.
    //
    // esp_lcd's bounce-buffer ISR refills the internal DMA buffers with a CPU memcpy()
    // from the PSRAM framebuffer. The official RGB driver intentionally skips the
    // framebuffer esp_cache_msync() path when a bounce buffer is active.
    //
    // Forcing Cache_WriteBack_Addr() here after every LVGL rectangle can stall the
    // external-memory/cache path long enough for the bounce refill ISR to miss its
    // deadline. On ESP32-P4 that produces exactly the visible whole-frame drift /
    // vertical shift which the driver then repairs at VSYNC.
  }

  void mapPoint(int16_t& x, int16_t& y) const {
    if (_rotation == 2) {
      x = DISPLAY_RGB_WIDTH - 1 - x;
      y = DISPLAY_RGB_HEIGHT - 1 - y;
    }
  }

  void draw16bitRGBBitmapCopy(int16_t x, int16_t y, const uint16_t* bitmap, int16_t w, int16_t h) {
    if (native_owned_) return;
    if (!framebuffer_ || !bitmap || w <= 0 || h <= 0) return;
    sync_.directDraw(framebuffer_);
    if (!framebuffer_) return;

    const int16_t src_stride = w;
    if ((x + w - 1) < 0 || (y + h - 1) < 0 || x > _max_x || y > _max_y) return;

    int16_t src_x = 0;
    int16_t src_y = 0;
    if (x < 0) { src_x = -x; w += x; x = 0; }
    if (y < 0) { src_y = -y; h += y; y = 0; }
    if ((x + w - 1) > _max_x) w = _max_x - x + 1;
    if ((y + h - 1) > _max_y) h = _max_y - y + 1;
    if (w <= 0 || h <= 0) return;

    const uint16_t* src = bitmap + ((int32_t)src_y * src_stride) + src_x;

    if (_rotation == 2) {
      const int16_t dst_x = DISPLAY_RGB_WIDTH - x - w;
      const int16_t dst_y = DISPLAY_RGB_HEIGHT - y - h;
      uint16_t* first = framebuffer_ + ((int32_t)dst_y * DISPLAY_RGB_WIDTH) + dst_x;

      // LVGL's tile stays in internal SRAM. Rotate/copy it directly into the
      // single PSRAM framebuffer, then commit the whole affected span once.
      for (int16_t j = 0; j < h; ++j) {
        uint16_t* dst = framebuffer_ + ((int32_t)(dst_y + h - 1 - j) * DISPLAY_RGB_WIDTH) + dst_x;
        for (int16_t i = 0; i < w; ++i) dst[w - 1 - i] = src[i];
        src += src_stride;
      }

      const size_t span_pixels = (size_t)(h - 1) * DISPLAY_RGB_WIDTH + (size_t)w;
      writeBack(first, span_pixels * sizeof(uint16_t));
      return;
    }

    uint16_t* first = framebuffer_ + ((int32_t)y * DISPLAY_RGB_WIDTH) + x;
    if (x == 0 && w == DISPLAY_RGB_WIDTH && src_stride == DISPLAY_RGB_WIDTH) {
      memcpy(first, src, (size_t)w * h * sizeof(uint16_t));
    } else {
      uint16_t* dst = first;
      for (int16_t j = 0; j < h; ++j) {
        memcpy(dst, src, (size_t)w * sizeof(uint16_t));
        src += src_stride;
        dst += DISPLAY_RGB_WIDTH;
      }
    }

    const size_t span_pixels = (size_t)(h - 1) * DISPLAY_RGB_WIDTH + (size_t)w;
    writeBack(first, span_pixels * sizeof(uint16_t));
  }

  OfeRgbFrameSync sync_;
  esp_lcd_panel_handle_t panel_ = nullptr;
  uint16_t* framebuffer_ = nullptr;
  size_t framebuffer_bytes_ = 0;
  bool native_owned_ = false;
  bool triple_requested_ = false;
  uint8_t* third_framebuffer_ = nullptr;
  OfeRgbTripleOwnership triple_;
};
