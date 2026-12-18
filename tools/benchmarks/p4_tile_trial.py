"""Pure source transform for the isolated, bounded P4 SRAM tile comparison."""


TILE_CLI = '''else if (!strcmp(command, "rgbtiles") || !strncmp(command, "rgbtiles ", 9)) {
    const char* argument = command + 8;
    while (*argument == ' ' || *argument == '\\t') ++argument;
    if (*argument) {
      uint32_t lines = 0, bytes = 0;
      if (!ofe_p4_tiles::parse(argument, lines) ||
          !ofe_p4_tiles::selection(DISPLAY_RGB_WIDTH, lines, p4_tile_capacity_bytes, bytes)) {
        debug_println("P4 TILES: unavailable size; use 60/64/68/72/76/80 within capacity");
        return;
      }
      if (!lvgl_ready || !lvgl_disp || !gfx || lvgl_draw_buf_psram ||
          !status.developer_mode || display_benchmark.active || fw_update_active || status.update_active) {
        debug_println("P4 TILES: not ready or finish benchmark/update");
        return;
      }
      if (bytes > lvgl_buf_bytes && heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) <
          ofe_display_memory::RUNTIME_RESERVE) {
        debug_println("P4 TILES: runtime memory reserve would be unsafe; retain current size");
        return;
      }
      if (!gfx->syncDrain()) { debug_println("P4 TILES: RGB acquisition failed"); return; }
      lv_display_set_buffers(lvgl_disp, lvgl_draw_buf, nullptr, bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
      lvgl_buf_bytes = bytes;
      lvgl_buf_pixels = bytes / sizeof(uint16_t);
      lv_obj_invalidate(lv_screen_active());
    }
    debug_printf("P4 TILES: active=%u capacity=%u lines; free=%u reserve=%u B (RAM only)\\n",
      (unsigned)(lvgl_buf_pixels / DISPLAY_RGB_WIDTH),
      (unsigned)(p4_tile_capacity_bytes / (DISPLAY_RGB_WIDTH * sizeof(uint16_t))),
      (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
      (unsigned)ofe_display_memory::RUNTIME_RESERVE);
  }
  '''


def patch_tile_source(source):
    def once(old, new):
        nonlocal source
        if source.count(old) != 1:
            raise ValueError('P4 tile anchor changed: ' + old[:100])
        source = source.replace(old, new, 1)

    once('#define OFE_MODULE_FW_PATCH 35', '#define OFE_MODULE_FW_PATCH 36')
    once('#define OFE_MODULE_FW_SUFFIX "RC-PhaseTrial"', '#define OFE_MODULE_FW_SUFFIX "RC-TileTrial"')
    once('#include <Arduino.h>', '#include <Arduino.h>\n#include <esp_system.h>\n#include "src/P4TileTrial.h"')
    once('#define LVGL_DRAW_BUFFER_LINES_FAST 60', '#define LVGL_DRAW_BUFFER_LINES_FAST 80')
    old = 'LVGL_DRAW_BUFFER_LINES_FAST, 56, 52, 48, 44, 40, 36, 32, 28, 24, 20, 16, 12, 8'
    if source.count(old) != 2:
        raise ValueError('P4 tile allocation fallback changed')
    source = source.replace(old, 'LVGL_DRAW_BUFFER_LINES_FAST, 76, 72, 68, 64, 60, 56, 52, 48, 44, 40, 36, 32, 28, 24, 20, 16, 12, 8')
    # Keep the existing radio/runtime guard and additionally budget the tasks
    # created after the early allocation, UI objects and measured startup costs.
    old = 'allocateDraw(bytes_try, display_wifi.drawBufferReserve())'
    if source.count(old) != 2:
        raise ValueError('P4 memory allocation guard changed')
    source = source.replace(old, 'allocateDraw(bytes_try, display_wifi.drawBufferReserve() + ofe_p4_tiles::late_startup_reserve)')
    once('static uint32_t lvgl_buf_bytes = 0;', 'static uint32_t lvgl_buf_bytes = 0;\nstatic uint32_t p4_tile_capacity_bytes = 0;')
    once('static bool p4_timing_enabled = true;', 'static bool p4_timing_enabled = false;')
    anchor = '  lvgl_disp = lv_display_create(screen_w, screen_h);'
    once(anchor, '''  p4_tile_capacity_bytes = lvgl_buf_bytes;
  if (lvgl_buf_pixels > screen_w * 60U) {
    lvgl_buf_pixels = screen_w * 60U;
    lvgl_buf_bytes = lvgl_buf_pixels * sizeof(uint16_t);
  }
''' + anchor)
    once(' || !strcmp(command, "rgbbench");',
         ' || !strcmp(command, "rgbbench") || !strcmp(command, "rgbtiles") || !strncmp(command, "rgbtiles ", 9);')
    once('else if (!strcmp(command, "rgbbench")) {', TILE_CLI + 'else if (!strcmp(command, "rgbbench")) {')
    once('  const uint32_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;\n  debug_printf("HEAP internal',
         '  debug_printf("P4 RESET: reason=%d; query retained boot reason (esp_reset_reason)\\n", (int)esp_reset_reason());\n'
         '  const uint32_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;\n  debug_printf("HEAP internal')
    once('  Serial.println("P4 PHASE:',
         '  debug_printf("P4 RESET: reason=%d\\n", (int)esp_reset_reason());\n  Serial.println("P4 PHASE:')
    return source
