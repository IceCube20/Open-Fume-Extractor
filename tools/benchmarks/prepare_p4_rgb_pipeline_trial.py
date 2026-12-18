"""Prepare/build an isolated ELECROW P4 RGB pipeline trial; never flash."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import zipfile

try:
    from . import prepare_rgb_render_trial as common
except ImportError:
    import prepare_rgb_render_trial as common

ROOT = Path(__file__).resolve().parents[2]
PRODUCTION = ROOT / 'Module/DisplayModule_P4_800x480'
TRIAL = Path(__file__).parent / 'DisplayP4PipelineTrial'
BUILD = ROOT / 'tools/tests/build-checks/p4-pipeline-trial'
DELIVERY = ROOT / 'firmware-tests/DisplayP4PipelineTrial'
FQBN = 'ofep4:esp32:ofep4:Renderer=ppaimage,UploadSpeed=921600'
VERSION = '1.0.31RC-PipelineTrial'
FILL_VERSION = '1.0.32RC-PpaFillTrial'
TIMING_VERSION = '1.0.33RC-TimingTrial'
PHASE_VERSION = '1.0.35RC-PhaseTrial'
TILE_VERSION = '1.0.36RC-TileTrial'
EVENT_VERSION = '1.0.37RC-EventTrial'
TIMING_REFERENCE_SHA256 = 'bcd376f799148374ac7ba3dd2fe5583b238a769adcb055075cddb2da79d98250'
TIMED_DRAWS = ('fill', 'label', 'letter', 'border', 'box_shadow', 'image', 'layer',
               'arc', 'blur', 'line', 'triangle', 'mask_rect')
PHASE_WRAPS = ('lv_obj_update_layout', 'lv_draw_add_task', 'lv_draw_finalize_task_creation',
               'lv_draw_dispatch', 'lv_draw_buf_flush_cache', 'lv_draw_buf_invalidate_cache',
               'lv_obj_send_event', 'lv_malloc', 'lv_malloc_zeroed', 'lv_realloc', 'lv_free')
PHASE_BENCH_CLI = '''else if (!strcmp(command, "rgbbench")) {
    if (display_benchmark.active || fw_update_active || status.update_active) {
      debug_println("P4 BENCH: finish benchmark/update before starting");
      return;
    }
    if (!lvgl_ready || !status.developer_mode || !ui_benchmark_list || !ui_benchmark_screen) {
      debug_println("P4 BENCH: display/developer benchmark not ready");
      return;
    }
    display_benchmark_open_event(nullptr);
    display_benchmark_start_event(nullptr);
    debug_println(display_benchmark.active ? "DISPLAY BENCHMARK STARTED: 12 seconds" : "P4 BENCH: start failed");
  }
  '''
IDF_COMMIT = 'b774170ff46c393eeb5e495ea37936038d3f4f4f'


def once(text, old, new):
    if text.count(old) != 1:
        raise ValueError('P4 pipeline anchor changed: ' + old[:100])
    return text.replace(old, new, 1)


def patch_source(source, driver):
    # Retain the owner's running optimization profile rather than its older
    # project defaults. PPA fill/image use was confirmed via COM15.
    source = once(source, '#define LVGL_DRAW_BUFFER_LINES_FAST 48', '#define LVGL_DRAW_BUFFER_LINES_FAST 60')
    source = once(source, '#define DISPLAY_LVGL_HANDLER_INTERVAL_MS 5', '#define DISPLAY_LVGL_HANDLER_INTERVAL_MS 2')
    source = once(source, 'static uint32_t lvgl_last_handler_ms = 0;',
                  'static uint32_t lvgl_last_handler_ms = 0;\n'
                  'static uint32_t lvgl_handler_wait_ms = DISPLAY_LVGL_HANDLER_INTERVAL_MS;')
    source = once(source, '(uint32_t)(lvgl_now - lvgl_last_handler_ms) >= DISPLAY_LVGL_HANDLER_INTERVAL_MS',
                  '(uint32_t)(lvgl_now - lvgl_last_handler_ms) >= lvgl_handler_wait_ms')
    source = once(source, '      lvgl_timer_handler_profiled();\n      lvgl_flush_canvas_if_dirty(fw_update_active);',
                  '      const uint32_t next_ms = lvgl_timer_handler_profiled();\n'
                  '      lvgl_handler_wait_ms = next_ms == 0 ? 1U :\n'
                  '          (next_ms < DISPLAY_LVGL_HANDLER_INTERVAL_MS ? next_ms : DISPLAY_LVGL_HANDLER_INTERVAL_MS);\n'
                  '      lvgl_flush_canvas_if_dirty(fw_update_active);')
    candidates = 'LVGL_DRAW_BUFFER_LINES_FAST, 44, 40, 36, 32, 28, 24, 20, 16, 12, 8'
    if source.count(candidates) != 2:
        raise ValueError('P4 draw-buffer fallback anchors changed')
    source = source.replace(candidates, 'LVGL_DRAW_BUFFER_LINES_FAST, 56, 52, 48, 44, 40, 36, 32, 28, 24, 20, 16, 12, 8')
    source = once(source, '    const uint32_t pixels_try = screen_w * lines_try[i];',
                  '    if (i && lines_try[i] >= LVGL_DRAW_BUFFER_LINES_FAST) continue;\n'
                  '    const uint32_t pixels_try = screen_w * lines_try[i];')
    source = once(source, '      const uint32_t pixels_try = screen_w * draw_buf_lines_try[i];',
                  '      if (i && draw_buf_lines_try[i] >= LVGL_DRAW_BUFFER_LINES_FAST) continue;\n'
                  '      const uint32_t pixels_try = screen_w * draw_buf_lines_try[i];')
    driver = once(driver, '''    uint16_t* dst = first;
    for (int16_t j = 0; j < h; ++j) {
      memcpy(dst, src, (size_t)w * sizeof(uint16_t));
      src += src_stride;
      dst += DISPLAY_RGB_WIDTH;
    }''', '''    if (x == 0 && w == DISPLAY_RGB_WIDTH && src_stride == DISPLAY_RGB_WIDTH) {
      memcpy(first, src, (size_t)w * h * sizeof(uint16_t));
    } else {
      uint16_t* dst = first;
      for (int16_t j = 0; j < h; ++j) {
        memcpy(dst, src, (size_t)w * sizeof(uint16_t));
        src += src_stride;
        dst += DISPLAY_RGB_WIDTH;
      }
    }''')
    # Reuse the tested ownership implementation, without inheriting S3 pins,
    # clock, memory SDK guard, orientation or draw-buffer size.
    source = once(source, '#include "src/OfeP4RgbDisplay.h"', driver.replace('#pragma once', ''))
    source = source.replace('OfeP4RgbDisplay', 'OfeEspLcdRgbDisplay')
    p4_perf = '  else if (!strcmp(command, "perf")) { serial_cli_print_perf(); p4_print_renderer_stats(); }'
    simple_perf = '  else if (!strcmp(command, "perf")) serial_cli_print_perf();'
    source = once(source, p4_perf, simple_perf)
    source = common.patch_page_flip(source, deferred=True)
    source = common.patch_copy_trial(source)
    source = common.patch_pipeline_trial(source)
    source = once(source, simple_perf, p4_perf)
    source = once(source, '#include <Arduino.h>', '''#define OFE_RGB_FONT_CACHE 1
#define OFE_RGB_DEFERRED_SYNC 1
#define OFE_RGB_SCHEDULED_SYNC 1
#include <Arduino.h>
#include <esp_idf_version.h>
#if !defined(CONFIG_IDF_TARGET_ESP32P4) || ESP_IDF_VERSION != ESP_IDF_VERSION_VAL(5, 5, 5)
#error "P4 pipeline trial requires the reviewed ESP32-P4 IDF 5.5.5 bounce driver"
#endif''')
    source, count = re.subn(r'(?m)^#define OFE_MODULE_FW_PATCH \d+$', '#define OFE_MODULE_FW_PATCH 31', source)
    if count != 1:
        raise ValueError('P4 firmware patch anchor changed')
    source = once(source, '#define OFE_MODULE_FW_SUFFIX "RC"', '#define OFE_MODULE_FW_SUFFIX "RC-PipelineTrial"')
    source = once(source, '#include "src/RgbTrialPageFlip.h"',
                  'static void debug_printf(const char* fmt, ...);\n'
                  '#define OFE_RGB_SYNC_PRINTF debug_printf\n#include "src/RgbTrialPageFlip.h"')
    source = once(source, '  Serial.printf("RGB COPY:', '  debug_printf("RGB COPY:')
    # Rotation zero uses a forward row copy, not direct GFX (which must repair
    # before sparse writes and would otherwise repair a whole scroll each tile).
    anchor = '  const uint16_t* pixels = reinterpret_cast<const uint16_t*>(px_map);'
    source = once(source, anchor, anchor + '''

#if DISPLAY_LVGL_FULL_REFRESH
#error "P4 pipeline trial requires PARTIAL SRAM tiles"
#endif
#if DISPLAY_ROTATION == 0
  {
    uint16_t* fb = gfx->getFramebuffer();
    const uint32_t copy_start = micros();
    if (!ofe_rgb_trial::copy0Direct(fb, DISPLAY_RGB_WIDTH, DISPLAY_RGB_HEIGHT,
          pixels, area->x1, area->y1, w, h, DISPLAY_RGB_INVERT_COLORS ? 0xFFFFU : 0U)) {
      debug_println("P4 RGB COPY: invalid tile; no framebuffer write");
      lv_display_flush_ready(disp);
      return;
    }
    const uint32_t elapsed = micros() - copy_start;
    rgb_trial_copy_us += elapsed;
    ++rgb_trial_copy_tiles;
    if (elapsed > rgb_trial_copy_max_us) rgb_trial_copy_max_us = elapsed;
    gfx->syncTile(area->x1, area->y1, w, h, lv_display_flush_is_last(disp));
    const uint32_t flush_elapsed_us = micros() - flush_start_us;
    ++perf_flush_calls;
    perf_pixels += (uint64_t)w * h;
    perf_flush_us += flush_elapsed_us;
    if (flush_elapsed_us > perf_flush_max_us) perf_flush_max_us = flush_elapsed_us;
    if (lv_display_flush_is_last(disp)) ++perf_frames;
    lv_display_flush_ready(disp);
    return;
  }
#elif DISPLAY_ROTATION != 2
#error "P4 pipeline trial supports only the board's normal or 180-degree orientation"
#endif
''')
    source = once(source, 'if (strcmp(argument, "bulk") && strcmp(argument, "direct"))',
                  'if (strcmp(argument, "direct"))')
    source = once(source, 'Usage: rgbcopy [bulk|direct];', 'Usage: rgbcopy [direct];')
    source = once(source, 'RGB COPY TRIAL: default direct; CLI rgbcopy bulk|direct; no extra buffer',
                  'P4 RGB COPY TRIAL: direct; no extra tile buffer')
    source = once(source, 'RGB PIPELINE TRIAL: default overlap;', 'P4 RGB PIPELINE TRIAL: default overlap;')
    # Detailed hooks are OFF, so reset sync counters at the ordinary start.
    start = source.index('static void display_benchmark_start_event(lv_event_t*) {')
    end = source.index('static void display_benchmark_back_event', start)
    section = source[start:end]
    section = once(section, '  display_benchmark_reset_counters(now);',
                   '  display_benchmark_reset_counters(now);\n  gfx->syncResetStatistics();')
    source = source[:start] + section + source[end:]
    start = source.index('class OfeEspLcdRgbDisplay : public Arduino_GFX {')
    end = source.index('static OfeEspLcdRgbDisplay* gfx', start)
    driver = source[start:end].replace('OfeEspLcdRgbDisplay', 'OfeP4RgbDisplay')
    driver = driver.replace('//   one full RGB565 framebuffer in PSRAM', '//   two full RGB565 framebuffers in PSRAM')
    driver = driver.replace('// A second PSRAM framebuffer is intentionally NOT allocated here because\n'
                            '    // LVGL is using PARTIAL rendering, so it would not provide true page flipping.',
                            '// Completed PARTIAL frames use explicit, confirmed ownership handoff.')
    source = source[:start] + '#include "src/OfeP4RgbDisplay.h"\n' + source[end:]
    source = source.replace('OfeEspLcdRgbDisplay', 'OfeP4RgbDisplay')
    return source, '#pragma once\n' + driver


def patch_fill_trial(source):
    source = once(source, '#include <lvgl.h>', '#include <lvgl.h>\n'
                  '#include "src/P4PpaFillTrial.h"\n'
                  'static ofe_p4_fill_trial::Selector p4_fill_selector;')
    source = once(source, '#define OFE_MODULE_FW_PATCH 31', '#define OFE_MODULE_FW_PATCH 32')
    source = once(source, '#define OFE_MODULE_FW_SUFFIX "RC-PipelineTrial"',
                  '#define OFE_MODULE_FW_SUFFIX "RC-PpaFillTrial"')
    source = once(source, '  lv_init();', '  lv_init();\n'
                  '  debug_printf("P4 PPA FILL selector: %s; default CPU <=2048 pixels; CLI ppafill 0..65536\\n",\n'
                  '    p4_fill_selector.install() ? "ready" : "unavailable (original renderer retained)");')
    source = once(source, 'static void p4_print_renderer_stats() {', '''static void p4_print_renderer_stats() {
  if (p4_fill_selector.installed()) {
    const auto fill = p4_fill_selector.statistics();
    debug_printf("P4 FILL EVAL: CPU <=%lu pixels | accepted=%lu CPU=%lu PPA=%lu | <=512=%lu <=2048=%lu <=8192=%lu; reset at benchmark start\\n",
      (unsigned long)p4_fill_selector.threshold(), (unsigned long)fill.fills,
      (unsigned long)fill.cpu, (unsigned long)fill.ppa, (unsigned long)fill.at_most_512,
      (unsigned long)fill.at_most_2048, (unsigned long)fill.at_most_8192);
  }''')
    source = once(source, 'static void display_benchmark_reset_counters(uint32_t now) {',
                  'static void display_benchmark_reset_counters(uint32_t now) {\n  p4_fill_selector.reset();')
    source = once(source, '    !strcmp(command, "rgbpipeline") || !strncmp(command, "rgbpipeline ", 12);',
                  '    !strcmp(command, "rgbpipeline") || !strncmp(command, "rgbpipeline ", 12) ||\n'
                  '    !strcmp(command, "ppafill") || !strncmp(command, "ppafill ", 8);')
    source = once(source, 'else if (!strcmp(command, "rgbpipeline") || !strncmp(command, "rgbpipeline ", 12)) {', '''else if (!strcmp(command, "ppafill") || !strncmp(command, "ppafill ", 8)) {
    const char* argument = command + 7;
    while (*argument == ' ' || *argument == '\\t') ++argument;
    if (*argument) {
      uint32_t pixels = 0;
      if (!ofe_p4_fill_trial::Selector::parse(argument, pixels)) {
        debug_println("Usage: ppafill [0..65536]; 0=original PPA, 2048=small fills on CPU");
        return;
      }
      if (display_benchmark.active || fw_update_active || status.update_active) {
        debug_println("PPA FILL: finish benchmark/update before changing selection");
        return;
      }
      if (!gfx->syncDrain() || !p4_fill_selector.select(pixels)) {
        debug_println("PPA FILL: not ready; no mode change");
        return;
      }
    }
    debug_printf("PPA FILL: installed=%u CPU <=%lu pixels (RAM only); run System > Benchmark\\n",
      (unsigned)p4_fill_selector.installed(), (unsigned long)p4_fill_selector.threshold());
  }
  else if (!strcmp(command, "rgbpipeline") || !strncmp(command, "rgbpipeline ", 12)) {''')
    return source


def patch_timing_trial(source):
    source = once(source, '#define OFE_MODULE_FW_PATCH 32', '#define OFE_MODULE_FW_PATCH 33')
    source = once(source, '#define OFE_MODULE_FW_SUFFIX "RC-PpaFillTrial"',
                  '#define OFE_MODULE_FW_SUFFIX "RC-TimingTrial"')
    source = once(source, '#include "src/P4PpaFillTrial.h"',
                  '#include "src/P4PpaFillTrial.h"\n#include "src/P4DrawTiming.h"')
    source = once(source, '  debug_printf("P4 PPA FILL selector:',
                  '  const bool p4_fill_ready = p4_fill_selector.install();\n'
                  '  if (p4_fill_ready) p4_fill_selector.select(65536);\n'
                  '  debug_printf("P4 PPA FILL selector:')
    source = once(source, '    p4_fill_selector.install() ? "ready"', '    p4_fill_ready ? "ready"')
    source = once(source, 'default CPU <=2048 pixels;', 'default CPU <=65536 pixels;')
    source = once(source, 'static void p4_print_renderer_stats() {', '''static bool p4_timing_enabled = true;
static bool p4_timing_pending = false;

static void p4_timing_report() {
  using namespace ofe_p4_timing;
  const auto& recorder = ofe_p4_timing::recorder();
  const auto& handler = recorder.sample(Kind::Handler);
  debug_printf("P4 TIME: enabled=%u valid=%u handlers=%lu frames=%lu outside-handler-calls=%lu\\n",
    (unsigned)p4_timing_enabled, (unsigned)recorder.valid(), (unsigned long)handler.calls,
    (unsigned long)perf_frames, (unsigned long)recorder.outsideCalls());
  if (!p4_timing_enabled || !handler.calls || !recorder.valid()) return;
  if (!perf_frames) {
    debug_println("P4 TIME: no completed frames; times not normalized");
    return;
  }
  const double divisor = 1000.0 * perf_frames;
  debug_printf("P4 TIME handler: total=%.3f other=%.3f ms/frame; wall time includes preemption and measurement overhead\\n",
    handler.inclusive_us / divisor, handler.exclusive_us / divisor);
  for (uint8_t i = 1; i < (uint8_t)Kind::Count; ++i) {
    const Kind kind = (Kind)i;
    const auto& sample = recorder.sample(kind);
    if (!sample.calls) continue;
    debug_printf("P4 TIME %s: calls=%lu inclusive=%.3f exclusive=%.3f ms/frame max=%.3f ms\\n",
      ofe_p4_timing::Timing::name(kind), (unsigned long)sample.calls,
      sample.inclusive_us / divisor, sample.exclusive_us / divisor, sample.max_us / 1000.0);
  }
}

static void p4_print_renderer_stats() {''')
    # The report needs the existing frame counter, declared below the renderer
    # logger in production. Keep only a prototype there and define after it.
    start = source.index('static void p4_timing_report() {')
    end = source.index('static void p4_print_renderer_stats()', start)
    report = source[start:end]
    source = source[:start] + 'static void p4_timing_report();\n\n' + source[end:]
    source = once(source, 'static uint32_t perf_frames = 0;', 'static uint32_t perf_frames = 0;\n\n' + report)
    source = once(source, 'static uint32_t lvgl_timer_handler_profiled() {',
                  'static uint32_t lvgl_timer_handler_profiled() {\n'
                  '  if (!display_benchmark.active && ofe_p4_timing::recorder().active()) ofe_p4_timing::recorder().stop();\n'
                  '  ofe_p4_timing::Scope timing(ofe_p4_timing::recorder(), ofe_p4_timing::Kind::Handler);')
    source = once(source, 'static void lvgl_flush_cb(lv_display_t* disp, const lv_area_t* area, uint8_t* px_map) {',
                  'static void lvgl_flush_cb(lv_display_t* disp, const lv_area_t* area, uint8_t* px_map) {\n'
                  '  ofe_p4_timing::Scope timing(ofe_p4_timing::recorder(), ofe_p4_timing::Kind::Flush);')
    source = once(source, 'static void display_benchmark_reset_counters(uint32_t now) {',
                  'static void display_benchmark_reset_counters(uint32_t now) {\n'
                  '  ofe_p4_timing::recorder().clear();\n  p4_timing_pending = false;')
    source = once(source, '  ui_benchmark_result = nullptr;\n  display_benchmark.active = false;',
                  '  ui_benchmark_result = nullptr;\n  display_benchmark.active = false;\n'
                  '  ofe_p4_timing::recorder().clear();\n  p4_timing_pending = false;')
    source = once(source, 'static void display_benchmark_finish(uint32_t now) {',
                  'static void display_benchmark_finish(uint32_t now) {\n  ofe_p4_timing::recorder().stop();')
    start = source.index('static void display_benchmark_finish(uint32_t now) {')
    end = source.index('static void display_benchmark_start_event', start)
    section = source[start:end]
    section = once(section, '  p4_print_renderer_stats();', '  p4_timing_report();\n  p4_print_renderer_stats();')
    source = source[:start] + section + source[end:]
    start = source.index('static void display_benchmark_start_event(lv_event_t*) {')
    end = source.index('static void display_benchmark_back_event', start)
    section = source[start:end]
    section = once(section, '  gfx->syncResetStatistics();',
                   '  gfx->syncResetStatistics();\n  p4_timing_pending = true;')
    source = source[:start] + section + source[end:]
    start = source.index('static void display_benchmark_tick() {')
    end = source.index('  const uint32_t now = millis();', start)
    source = source[:end] + '''  if (p4_timing_pending) {
    if (!gfx->syncDrain()) {
      display_benchmark.active = false;
      ofe_p4_timing::recorder().clear();
      p4_timing_pending = false;
      debug_println("DISPLAY BENCHMARK INVALID: RGB acquisition before timing failed");
      return;
    }
    const uint32_t started = millis();
    display_benchmark_reset_counters(started);
    gfx->syncResetStatistics();
    display_benchmark.started_ms = started;
    display_benchmark.last_step_ms = started;
    display_benchmark.previous_master_ms = last_master_ms;
    display_benchmark.cpu_peak = cpu_load_pct;
    ofe_p4_timing::begin(p4_timing_enabled);
  }
''' + source[end:]
    source = once(source, '    !strcmp(command, "ppafill") || !strncmp(command, "ppafill ", 8);',
                  '    !strcmp(command, "ppafill") || !strncmp(command, "ppafill ", 8) ||\n'
                  '    !strcmp(command, "rgbtiming") || !strncmp(command, "rgbtiming ", 10);')
    source = once(source, 'else if (!strcmp(command, "ppafill") || !strncmp(command, "ppafill ", 8)) {', '''else if (!strcmp(command, "rgbtiming") || !strncmp(command, "rgbtiming ", 10)) {
    const char* argument = command + 9;
    while (*argument == ' ' || *argument == '\\t') ++argument;
    if (*argument) {
      if (strcmp(argument, "on") && strcmp(argument, "off")) {
        debug_println("Usage: rgbtiming [on|off]; timing is active only during System > Benchmark");
        return;
      }
      if (display_benchmark.active || fw_update_active || status.update_active) {
        debug_println("P4 TIME: finish benchmark/update before changing selection");
        return;
      }
      p4_timing_enabled = !strcmp(argument, "on");
      ofe_p4_timing::recorder().clear();
    }
    debug_printf("P4 TIME selection=%s (RAM only); no timing clocks outside benchmark\\n", p4_timing_enabled ? "on" : "off");
  }
  else if (!strcmp(command, "ppafill") || !strncmp(command, "ppafill ", 8)) {''')
    return source


def archive_timing_reference():
    trial, _, delivery, _ = trial_paths(timing_trial=True)
    archive = delivery / ('reference-' + TIMING_VERSION + '.zip')
    if not archive.exists():
        manifest_bytes = (trial / 'pipeline-trial-manifest.json').read_bytes()
        manifest = json.loads(manifest_bytes)
        record_bytes = (delivery / 'build-verification.json').read_bytes()
        record = json.loads(record_bytes)
        if manifest['version'] != TIMING_VERSION or record['version'] != TIMING_VERSION:
            raise ValueError('Original timing reference must be present before preparing the phase trial')
        if record['files'][trial.name + '.ino.bin'] != TIMING_REFERENCE_SHA256:
            raise ValueError('Timing reference differs from the confirmed original image')
        entries = {'source/pipeline-trial-manifest.json': manifest_bytes,
                   'firmware/build-verification.json': record_bytes}
        for prefix, folder, checksums in (('source/', trial, manifest['files_sha256']),
                                           ('firmware/', delivery, record['files'])):
            for name, checksum in checksums.items():
                path = (folder / name).resolve()
                if not path.is_relative_to(folder.resolve()):
                    raise ValueError('Reference path outside source/artifact folder')
                data = path.read_bytes()
                if common.digest(data) != checksum:
                    raise ValueError('Reference checksum changed: ' + name)
                entries[prefix + name] = data
        with zipfile.ZipFile(archive, 'x', compression=zipfile.ZIP_DEFLATED) as snapshot:
            for name, data in entries.items():
                snapshot.writestr(name, data)
    with zipfile.ZipFile(archive) as snapshot:
        manifest = json.loads(snapshot.read('source/pipeline-trial-manifest.json'))
        record = json.loads(snapshot.read('firmware/build-verification.json'))
        if manifest['version'] != TIMING_VERSION or record['version'] != TIMING_VERSION:
            raise ValueError('Unexpected archived reference version')
        if record['files'][trial.name + '.ino.bin'] != TIMING_REFERENCE_SHA256:
            raise ValueError('Unexpected archived timing reference image')
        for prefix, checksums in (('source/', manifest['files_sha256']), ('firmware/', record['files'])):
            for name, checksum in checksums.items():
                if common.digest(snapshot.read(prefix + name)) != checksum:
                    raise ValueError('Archived reference checksum changed: ' + name)
    print('PASS: confirmed 1.0.33 source and binaries archived/verified: ' + str(archive), flush=True)


def phase_recorder_header():
    text = (Path(__file__).parent / 'P4TimingRecorder.h').read_text()
    text = once(text, 'PpaFill, PpaBlend, Count',
                'PpaFill, PpaBlend, Layout, TaskAdd, TaskFinalize, Dispatch, CacheFlush, CacheInvalidate, Events, Memory, Count')
    text = once(text, 'max_depth = 16', 'max_depth = 32')
    text = once(text, '"mask", "blur", "PPA-fill", "PPA-blend"};',
                '"mask", "blur", "PPA-fill", "PPA-blend", "layout", "task-add", "task-finalize",\n'
                '      "dispatch", "cache-flush", "cache-invalidate", "events", "memory"};\n'
                '    static_assert(sizeof(names) / sizeof(names[0]) == static_cast<uint8_t>(Kind::Count), "Phase name table changed");')
    return text.encode()


def trial_paths(fill_trial=False, timing_trial=False, phase_trial=False, tile_trial=False, event_trial=False):
    if event_trial:
        return (Path(__file__).parent / 'DisplayP4TimingTrial',
                ROOT / 'tools/tests/build-checks/p4-timing-trial',
                ROOT / 'firmware-tests/DisplayP4EventTrial', EVENT_VERSION)
    if tile_trial:
        return (Path(__file__).parent / 'DisplayP4TimingTrial',
                ROOT / 'tools/tests/build-checks/p4-timing-trial',
                ROOT / 'firmware-tests/DisplayP4TileTrial', TILE_VERSION)
    if phase_trial:
        # Reuse the mutable timing sketch/cache, just as the S3 trial variants do.
        # Version 1.0.33 is archived before the working sources can be replaced.
        return (Path(__file__).parent / 'DisplayP4TimingTrial',
                ROOT / 'tools/tests/build-checks/p4-timing-trial',
                ROOT / 'firmware-tests/DisplayP4PhaseTrial', PHASE_VERSION)
    if timing_trial:
        return (Path(__file__).parent / 'DisplayP4TimingTrial',
                ROOT / 'tools/tests/build-checks/p4-timing-trial',
                ROOT / 'firmware-tests/DisplayP4TimingTrial', TIMING_VERSION)
    if fill_trial:
        return (Path(__file__).parent / 'DisplayP4PpaFillTrial',
                ROOT / 'tools/tests/build-checks/p4-ppa-fill-trial',
                ROOT / 'firmware-tests/DisplayP4PpaFillTrial', FILL_VERSION)
    return TRIAL, BUILD, DELIVERY, VERSION


def generated_files(fill_trial=False, timing_trial=False, phase_trial=False, tile_trial=False, event_trial=False):
    phase_trial = phase_trial or tile_trial or event_trial
    timing_trial = timing_trial or phase_trial
    files = {}
    for path in sorted(PRODUCTION.rglob('*')):
        relative = path.relative_to(PRODUCTION)
        if (not path.is_file() or path.is_symlink() or 'build' in relative.parts or
                'privateconfig' in path.name.lower() or path.name in common.PRODUCTION_ONLY_HEADERS or
                path.suffix.lower() not in ('.ino', '.h', '.c', '.cpp', '.csv')):
            continue
        files[relative.as_posix()] = common.legacy_input(PRODUCTION, relative)
    original = files.pop('DisplayModule_P4_800x480.ino')
    source, driver = patch_source(original.decode('utf-8-sig'), files['src/OfeP4RgbDisplay.h'].decode('utf-8-sig'))
    if fill_trial or timing_trial:
        source = patch_fill_trial(source)
        files['src/P4PpaFillTrial.h'] = (Path(__file__).parent / 'P4PpaFillTrial.h').read_bytes()
    if timing_trial:
        source = patch_timing_trial(source)
        for name in ('P4TimingRecorder.h', 'P4DrawTiming.h', 'P4DrawTiming.cpp'):
            files['src/' + name] = (Path(__file__).parent / name).read_bytes()
        ppa = files['src/OfeP4Ppa.cpp'].decode()
        ppa = once(ppa, '#include "OfeP4Ppa.h"', '#include "OfeP4Ppa.h"\n#include "P4DrawTiming.h"')
        for operation, kind in (('fill', 'PpaFill'), ('blend', 'PpaBlend')):
            anchor = '    const uint32_t started = micros();\n    const esp_err_t result = __real_ppa_do_' + operation
            ppa = once(ppa, anchor, '    ofe_p4_timing::Scope timing(ofe_p4_timing::recorder(), ofe_p4_timing::Kind::' + kind + ');\n' + anchor)
        files['src/OfeP4Ppa.cpp'] = ppa.encode()
    if phase_trial:
        source = once(source, '#define OFE_MODULE_FW_PATCH 33', '#define OFE_MODULE_FW_PATCH 35')
        source = once(source, '#define OFE_MODULE_FW_SUFFIX "RC-TimingTrial"',
                      '#define OFE_MODULE_FW_SUFFIX "RC-PhaseTrial"')
        source = once(source, '  serial_console_begin();', '  serial_console_begin();\n'
                      '  Serial.println("P4 PHASE: layout/tasks/events/memory/cache; original renderer unchanged");')
        source = once(source, '    !strcmp(command, "rgbtiming") || !strncmp(command, "rgbtiming ", 10);',
                      '    !strcmp(command, "rgbtiming") || !strncmp(command, "rgbtiming ", 10) || !strcmp(command, "rgbbench");')
        anchor = 'else if (!strcmp(command, "rgbtiming") || !strncmp(command, "rgbtiming ", 10)) {'
        source = once(source, anchor, PHASE_BENCH_CLI + anchor)
        files['src/P4TimingRecorder.h'] = phase_recorder_header()
        files['src/P4DrawTiming.cpp'] += b'\n#include "P4PhaseWrappers.inc.h"\n'
        files['src/P4PhaseWrappers.inc.h'] = (Path(__file__).parent / 'P4PhaseWrappers.inc.h').read_bytes()
    if tile_trial:
        try:
            from .p4_tile_trial import patch_tile_source
        except ImportError:
            from p4_tile_trial import patch_tile_source
        source = patch_tile_source(source)
        files['src/P4TileTrial.h'] = (Path(__file__).parent / 'P4TileTrial.h').read_bytes()
    if event_trial:
        try:
            from .p4_event_trial import patch_event_source, patch_event_wrapper, REVIEWED_LVGL
        except ImportError:
            from p4_event_trial import patch_event_source, patch_event_wrapper, REVIEWED_LVGL
        source = patch_event_source(source)
        files['src/P4PhaseWrappers.inc.h'] = patch_event_wrapper(files['src/P4PhaseWrappers.inc.h'].decode()).encode()
        for name in ('P4EventTrial.h', 'P4NoopEventPolicy.h', 'P4EventFastPath.inc.h'):
            files['src/' + name] = (Path(__file__).parent / name).read_bytes()
    trial, _, _, version = trial_paths(fill_trial, timing_trial, phase_trial, tile_trial, event_trial)
    files[trial.name + '.ino'] = source.encode()
    files['src/OfeP4RgbDisplay.h'] = driver.encode()
    files['SproutIcon.h'] = (PRODUCTION.parent / 'DisplayModule_320x480/SproutIcon.h').read_bytes()
    for name in ('RgbTrialDirtyRows.h', 'RgbTrialDeferredRows.h', 'RgbTrialPageFlip.h', 'RgbTrialTileCopy.h'):
        files['src/' + name] = (Path(__file__).parent / name).read_bytes()
    options = files['build_opt.h'].decode()
    options = re.sub(r'(?m)^-DOFE_RGB_RENDER_DIAGNOSTICS=\d+\s*$', '', options)
    files['build_opt.h'] = (options + '\n-DOFE_RGB_RENDER_DIAGNOSTICS=0\n-DOFE_RGB_WIDGET_POOL_PSRAM=1\n').encode()
    manifest = {'experimental': True, 'hardware_verified': False, 'version': version,
                'source_sha256': common.digest(original), 'idf_commit': IDF_COMMIT,
                'files_sha256': {name: common.digest(data) for name, data in files.items()}}
    if event_trial:
        manifest['reviewed_lvgl_sources'] = REVIEWED_LVGL
    files['pipeline-trial-manifest.json'] = (json.dumps(manifest, indent=2) + '\n').encode()
    return files


def prepare(check=False, fill_trial=False, timing_trial=False, phase_trial=False, tile_trial=False, event_trial=False):
    if event_trial:
        try:
            from .p4_event_trial import verify_lvgl
        except ImportError:
            from p4_event_trial import verify_lvgl
        verify_lvgl()
    if phase_trial or tile_trial or event_trial:
        archive_timing_reference()
    trial, _, _, _ = trial_paths(fill_trial, timing_trial, phase_trial, tile_trial, event_trial)
    for name, data in generated_files(fill_trial, timing_trial, phase_trial, tile_trial, event_trial).items():
        path = trial / name
        if check:
            if not path.is_file() or path.read_bytes() != data:
                raise ValueError('P4 pipeline trial is stale: ' + name)
        elif not path.exists() or path.read_bytes() != data:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
    print('PASS: isolated P4 pipeline trial ' + ('verified' if check else 'prepared'), flush=True)


def build(fill_trial=False, timing_trial=False, phase_trial=False, tile_trial=False, event_trial=False):
    phase_trial = phase_trial or tile_trial or event_trial
    timing_trial = timing_trial or phase_trial
    trial, build_dir, delivery, version = trial_paths(fill_trial, timing_trial, phase_trial, tile_trial, event_trial)
    cli = Path(os.environ['ProgramFiles']) / 'Arduino IDE/resources/app/lib/backend/resources/arduino-cli.exe'
    platform = Path.home() / 'Documents/Arduino/hardware/ofep4/esp32'
    sdk = Path.home() / 'Documents/Arduino/ofe-p4-high-performance/sdk/esp32p4_es'
    if IDF_COMMIT not in (sdk / 'versions.txt').read_text():
        raise ValueError('P4 SDK driver version changed; review ownership contract before building')
    build_dir.mkdir(parents=True, exist_ok=True)
    log = build_dir / 'build.log'
    command = [str(cli), 'compile', '--fqbn', FQBN, '--jobs', '4', '--build-path', str(build_dir / 'build'),
               '--output-dir', str(delivery), str(trial)]
    if timing_trial:
        flags = '-Wl,--wrap=ppa_do_fill -Wl,--wrap=ppa_do_blend ' + ' '.join(
            '-Wl,--wrap=lv_draw_sw_' + name for name in TIMED_DRAWS)
        if phase_trial:
            flags += ' ' + ' '.join('-Wl,--wrap=' + name for name in PHASE_WRAPS)
        command[2:2] = ['--build-property', 'compiler.c.elf.extra_flags=' + flags]
    print('Building P4 pipeline image; no flash. Log: ' + str(log), flush=True)
    with log.open('w', encoding='utf-8') as stream:
        result = subprocess.run(command, cwd=ROOT, stdout=stream, stderr=subprocess.STDOUT)
    print('\n'.join(log.read_text(encoding='utf-8', errors='replace').splitlines()[-30:]), flush=True)
    if result.returncode:
        raise SystemExit(result.returncode)
    binary = (delivery / (trial.name + '.ino.bin')).read_bytes()
    if binary[0] != 0xE9 or int.from_bytes(binary[12:14], 'little') != 18 or len(binary) > 3342336:
        raise ValueError('Invalid P4 application image or partition overflow')
    for marker in (b'target=DISPLAY_P4_800X480;version=' + version.encode() + b';',
                   b'RGB PIPELINE: mode=', b'RGB COPY: mode=', b'LVGL original font cache:',
                   b'PPA-fill+image (blocking)',
                   b'LVGL render diagnostics: OFF (production build)'):
        if marker not in binary:
            raise ValueError('Missing P4 diagnostic marker: ' + repr(marker))
    if b'LVGL render diagnostics: ARMED' in binary:
        raise ValueError('Unexpected detailed profiling in P4 comparison')
    if (fill_trial or timing_trial) and b'P4 FILL EVAL:' not in binary:
        raise ValueError('Missing PPA fill selector')
    if timing_trial and b'P4 TIME handler:' not in binary:
        raise ValueError('Missing lightweight timing diagnostics')
    if phase_trial and b'P4 PHASE: layout/tasks/events/memory/cache' not in binary:
        raise ValueError('Missing phase diagnostic marker')
    if phase_trial and b'DISPLAY BENCHMARK STARTED: 12 seconds' not in binary:
        raise ValueError('Missing GUI-locked serial benchmark entry point')
    if tile_trial and b'P4 TILES: active=' not in binary:
        raise ValueError('Missing bounded tile selection diagnostic')
    if event_trial and b'P4 EVENTS: enabled=' not in binary:
        raise ValueError('Missing reversible event fast path')
    shutil.copy2(platform / 'tools/partitions/boot_app0.bin', delivery / 'boot_app0.bin')
    record = {'experimental': True, 'hardware_verified': False, 'version': version,
              'fqbn': FQBN, 'idf_commit': IDF_COMMIT, 'chip_id': 18,
              'bootloader_offset': 0x2000, 'rotation_degrees': 0, 'pclk_hz': 24000000,
              'bounce_lines': 20, 'draw_lines_max': 80 if tile_trial else 60, 'psram_mhz': 200, 'flash_mhz': 80,
              'renderer': 'ppaimage', 'handler_ms_max': 2, 'widget_pool_psram': True,
              'pipeline': True, 'font_cache': True, 'detailed_profiling': False,
              'ppa_fill_trial': fill_trial or timing_trial, 'lightweight_timing_trial': timing_trial,
              'phase_timing_trial': phase_trial,
              'tile_trial': tile_trial,
              'event_trial': event_trial,
              'files': {p.name: common.digest(p.read_bytes()) for p in delivery.iterdir()
                        if p.suffix in ('.bin', '.elf')}}
    (delivery / 'build-verification.json').write_text(json.dumps(record, indent=2) + '\n')
    print('PASS: complete P4 trial linked; SHA256 ' + hashlib.sha256(binary).hexdigest(), flush=True)


def verify(fill_trial=False, timing_trial=False, phase_trial=False, tile_trial=False, event_trial=False):
    if event_trial:
        try:
            from .p4_event_trial import verify_lvgl
        except ImportError:
            from p4_event_trial import verify_lvgl
        verify_lvgl()
    phase_trial = phase_trial or tile_trial or event_trial
    timing_trial = timing_trial or phase_trial
    trial, build_dir, delivery, version = trial_paths(fill_trial, timing_trial, phase_trial, tile_trial, event_trial)
    record = json.loads((delivery / 'build-verification.json').read_text())
    if record['version'] != version or record['fqbn'] != FQBN:
        raise ValueError('Stale trial build/version')
    for name, digest in record['files'].items():
        if common.digest((delivery / name).read_bytes()) != digest:
            raise ValueError('Artifact checksum changed: ' + name)
    manifest = json.loads((trial / 'pipeline-trial-manifest.json').read_text())
    production = PRODUCTION / 'DisplayModule_P4_800x480.ino'
    if common.digest(common.legacy_input(PRODUCTION, production.name)) != manifest['source_sha256']:
        raise ValueError('Production source changed since trial preparation')
    base = trial.name + '.ino'
    for name in (base + '.bin', base + '.elf', base + '.partitions.bin'):
        if (delivery / name).read_bytes() != (build_dir / 'build' / name).read_bytes():
            raise ValueError('Delivery differs from linked build: ' + name)
    nm = Path.home() / 'AppData/Local/Arduino15/packages/esp32/tools/esp-rv32/2601/bin/riscv32-esp-elf-nm.exe'
    symbols = subprocess.run([str(nm), '-g', '--defined-only', str(delivery / (base + '.elf'))],
                             capture_output=True, text=True, check=True).stdout
    required = ('lv_draw_ppa_init', 'lv_draw_ppa_fill', '__wrap_ppa_do_fill', 'ppa_do_fill',
                'ofe_p4_ppa_cache_line_size', 'lv_draw_ppa_img', '__wrap_ppa_do_blend', 'ppa_do_blend')
    if timing_trial:
        required += tuple('__wrap_lv_draw_sw_' + name for name in TIMED_DRAWS)
        required += tuple('lv_draw_sw_' + name for name in TIMED_DRAWS)
    if phase_trial:
        required += tuple('__wrap_' + name for name in PHASE_WRAPS)
        required += PHASE_WRAPS
    for name in required:
        if len(re.findall(r'(?m)^\S+ T ' + re.escape(name) + r'$', symbols)) != 1:
            raise ValueError('Missing or ambiguous PPA symbol: ' + name)
    link_map = (build_dir / 'build' / (base + '.map')).read_text(errors='replace').replace('\\', '/')
    if '/ofe-p4-high-performance/sdk/esp32p4_es/' not in link_map or '/esp32p4_es-libs/3.3.12/' in link_map:
        raise ValueError('Unexpected P4 SDK link origin')
    print('PASS: artifact hashes, archived reference source, delivery/build identity, PPA symbols and custom SDK origin')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    actions = parser.add_mutually_exclusive_group()
    actions.add_argument('--check', action='store_true')
    actions.add_argument('--build', action='store_true')
    actions.add_argument('--verify', action='store_true', help='Verify completed artifacts and actual PPA linkage')
    actions.add_argument('--archive-timing', action='store_true', help='Archive/verify the exact confirmed 1.0.33 source and artifacts')
    variants = parser.add_mutually_exclusive_group()
    variants.add_argument('--fill-trial', action='store_true', help='Isolated 1.0.32 PPA small-fill comparison')
    variants.add_argument('--timing-trial', action='store_true', help='Isolated 1.0.33 lightweight timing diagnosis')
    variants.add_argument('--phase-trial', action='store_true', help='1.0.35 phase timing; normal firmware remains unchanged')
    variants.add_argument('--tile-trial', action='store_true', help='1.0.36 bounded SRAM tile comparison; default B60')
    variants.add_argument('--event-trial', action='store_true', help='1.0.37 reversible no-op drawing notification fast path')
    args = parser.parse_args()
    if args.archive_timing:
        archive_timing_reference()
        raise SystemExit(0)
    prepare(args.check or args.verify, args.fill_trial, args.timing_trial, args.phase_trial, args.tile_trial, args.event_trial)
    if args.build:
        build(args.fill_trial, args.timing_trial, args.phase_trial, args.tile_trial, args.event_trial)
    if args.build or args.verify:
        verify(args.fill_trial, args.timing_trial, args.phase_trial, args.tile_trial, args.event_trial)
