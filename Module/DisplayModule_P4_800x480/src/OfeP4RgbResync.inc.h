#pragma once
static void apply_pending_rgb_resync() {
  if (!lvgl_ready || !gfx || fw_update_active || status.update_active ||
      display_benchmark.active || display_orientation.pending()) return;
  if (!rgb_resync_pending.exchange(false, std::memory_order_relaxed)) return;
  // Only the GUI owner may drain and resubmit its framebuffers.
  backlight_off();
  if (!render_sync_drain()) native_render_fail("RGB resync drain failed");
  if (render_native()) lv_display_flush_ready(lvgl_disp);
  lv_obj_invalidate(lv_screen_active());
  lv_refr_now(lvgl_disp);
  lvgl_flush_canvas_if_dirty(true);
  if (!render_sync_drain()) native_render_fail("RGB resync present failed");
  if (render_native()) lv_display_flush_ready(lvgl_disp);
  const bool requested = gfx->requestDmaResync();
  if (requested) delay(40); // More than two scan periods at the fixed 24 MHz profile.
  apply_backlight();
  debug_println(requested ? "RGB RESYNC: requested at VSYNC; check image alignment" :
                           "RGB RESYNC: driver rejected request; image alignment unconfirmed");
}
