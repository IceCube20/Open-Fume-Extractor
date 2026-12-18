#pragma once
static void apply_pending_display_rotation() {
  if (!lvgl_ready || fw_update_active || status.update_active || display_benchmark.active) return;
  uint8_t degrees;
  if (!display_orientation.take(degrees)) return;
  backlight_off();
#if defined(OFE_DISPLAY_ORIENTATION_RGB)
  if (!render_sync_drain()) native_render_fail("orientation drain failed");
  if (render_native()) lv_display_flush_ready(lvgl_disp);
#elif defined(OFE_ST7796_DMA_PATH) && OFE_ST7796_DMA_PATH
  st7796_complete_flush(lvgl_disp);
#endif
#if defined(DISPLAY_QSPI_ASYNC_FULL_FRAME) && DISPLAY_QSPI_ASYNC_FULL_FRAME
  qspi_collect_full_frame(true);
#endif
  if (lvgl_touch_indev) {
    lv_indev_reset(lvgl_touch_indev, nullptr);
    lv_indev_wait_release(lvgl_touch_indev);
  }
  display_orientation.activate(degrees);
#if defined(OFE_DISPLAY_ORIENTATION_RGB)
  gfx->setRotation(render_rotation());
  if (render_native())
    lv_display_set_render_mode(lvgl_disp, render_direct() ? LV_DISPLAY_RENDER_MODE_DIRECT : LV_DISPLAY_RENDER_MODE_FULL);
#endif
  // FULL->DIRECT must invalidate the whole screen: old sync areas are removed
  // before LVGL copies anything from a framebuffer in the previous orientation.
  lv_obj_invalidate(lv_screen_active());
  lv_refr_now(lvgl_disp);
  lvgl_flush_canvas_if_dirty(true);
#if defined(OFE_DISPLAY_ORIENTATION_RGB)
  if (!render_sync_drain()) native_render_fail("orientation present failed");
  if (render_native()) lv_display_flush_ready(lvgl_disp);
#elif defined(OFE_ST7796_DMA_PATH) && OFE_ST7796_DMA_PATH
  st7796_complete_flush(lvgl_disp);
#endif
#if defined(DISPLAY_QSPI_ASYNC_FULL_FRAME) && DISPLAY_QSPI_ASYNC_FULL_FRAME
  qspi_collect_full_frame(true);
#endif
  display_orientation.finish();
  lv_update_display_settings_widgets(true);
  apply_backlight();
}
