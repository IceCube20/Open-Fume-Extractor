"""Prepare/build an isolated 80 MHz RGB profiler image; never install or flash."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[2]
PRODUCTION = ROOT / 'Module/DisplayModule_800x480'
TRIAL = Path(__file__).parent / 'DisplayRgbRenderTrial'
BUILD = ROOT / 'tools/tests/build-checks/rgb-render-trial'
DELIVERY = ROOT / 'firmware-tests/DisplayRgbRenderTrial'
BASELINES = Path(__file__).parent / 'baselines/rgb-rendering'
PRODUCTION_ONLY_HEADERS = {'OfeRgbFrameSync.h', 'OfeRgbDirtyRows.h', 'OfeRgbDeferredRows.h',
                           'OfeRgbTileTransfer.h', 'OfeP4FillSelector.h'}


def legacy_input(folder, relative):
    archived = BASELINES / folder.name / relative
    return (archived if archived.is_file() else folder / relative).read_bytes()


def digest(data):
    return hashlib.sha256(data).hexdigest()


def patch_page_flip(text, deferred=False):
    def replace_once(old, new):
        nonlocal text
        if text.count(old) != 1:
            raise ValueError('Page flip source anchor changed: ' + old[:80])
        text = text.replace(old, new, 1)

    replace_once('class OfeEspLcdRgbDisplay : public Arduino_GFX {',
                 '#include "src/RgbTrialPageFlip.h"\nclass OfeEspLcdRgbDisplay : public Arduino_GFX {')
    start = text.index('class OfeEspLcdRgbDisplay : public Arduino_GFX {')
    end = text.index('static OfeEspLcdRgbDisplay* gfx', start)
    driver = text[start:end]
    driver = driver.replace('.num_fbs = 1,', '.num_fbs = 2,', 1)
    driver = driver.replace('    // Stable ESP32-S3 RGB topology:',
                            '    // Experimental double-buffer topology (PARTIAL + explicit handoff):', 1)
    driver = driver.replace('    // A second PSRAM framebuffer is intentionally NOT allocated here because\n'
                            '    // LVGL is using PARTIAL rendering, so it would not provide true page flipping.',
                            '    // Each completed LVGL refresh is submitted once; dirty spans synchronize the released buffer.')
    driver = driver.replace('    err = esp_lcd_panel_init(panel_);',
                            '    if (!sync_.attach(panel_)) return false;\n    err = esp_lcd_panel_init(panel_);', 1)
    driver = driver.replace('    void* fb0 = nullptr;', '    void* fb0 = nullptr;\n    void* fb1 = nullptr;', 1)
    driver = driver.replace('esp_lcd_rgb_panel_get_frame_buffer(panel_, 1, &fb0)',
                            'esp_lcd_rgb_panel_get_frame_buffer(panel_, 2, &fb0, &fb1)', 1)
    driver = driver.replace('if (err != ESP_OK || !fb0)', 'if (err != ESP_OK || !fb0 || !fb1)', 1)
    driver = driver.replace('    framebuffer_ = static_cast<uint16_t*>(fb0);',
                            '    sync_.begin(fb0);\n    framebuffer_ = static_cast<uint16_t*>(fb1);', 1)
    driver = driver.replace('RGB panel: single PSRAM framebuffer=', 'RGB panel: SYNC double PSRAM framebuffer=', 1)
    driver = driver.replace('  void flush(bool force_flush = false) override {\n'
                            '    if (framebuffer_ && force_flush) writeBack(framebuffer_, framebuffer_bytes_);\n  }',
                            '  void flush(bool force_flush = false) override {\n'
                            '    if (framebuffer_ && force_flush) {\n'
                            '      sync_.damage(0, 0, DISPLAY_RGB_WIDTH, DISPLAY_RGB_HEIGHT);\n'
                            '      sync_.present(panel_, framebuffer_);\n    }\n  }\n'
                            '  void syncTile(int x, int y, int w, int h, bool last) {\n'
                            '    sync_.damage(x, y, w, h);\n'
                            '    if (last) sync_.present(panel_, framebuffer_);\n  }\n'
                            '  void syncReport() const { sync_.report(); }', 1)
    driver = driver.replace('  esp_lcd_panel_handle_t panel_ = nullptr;',
                            '  RgbTrialPageFlip sync_;\n  esp_lcd_panel_handle_t panel_ = nullptr;', 1)
    if deferred:
        for anchor in ('    if (!framebuffer_) return;\n',
                       '    if (!framebuffer_ || w <= 0 || h <= 0) return;\n',
                       '    if (!framebuffer_ || !bitmap || w <= 0 || h <= 0) return;\n'):
            if driver.count(anchor) != 1:
                raise ValueError('Direct draw source anchor changed: ' + anchor)
            driver = driver.replace(anchor, anchor + '    sync_.directDraw(framebuffer_);\n', 1)
        driver = driver.replace('  void syncReport() const { sync_.report(); }',
                                '  void syncReport() const { sync_.report(); }\n'
                                '  void syncResetStatistics() { sync_.resetStatistics(); }', 1)
    text = text[:start] + driver + text[end:]
    replace_once('  if (!gfx || w <= 0 || h <= 0) {',
                 '  if (!gfx || !gfx->getFramebuffer() || w <= 0 || h <= 0) {')
    replace_once('  }\n\n  const uint32_t flush_elapsed_us = micros() - flush_start_us;\n  perf_flush_calls++;',
                 '  }\n\n  gfx->syncTile(DISPLAY_RGB_WIDTH - area->x2 - 1,\n'
                 '                DISPLAY_RGB_HEIGHT - area->y2 - 1, w, h, lv_display_flush_is_last(disp));\n'
                 '  const uint32_t flush_elapsed_us = micros() - flush_start_us;\n  perf_flush_calls++;')
    replace_once('  render_diagnostics_report(now);',
                 '  render_diagnostics_report(now);\n  gfx->syncReport();')
    if deferred:
        replace_once('    ofe_lv_profile_start();', '    gfx->syncResetStatistics();\n    ofe_lv_profile_start();')
    return text


def patch_copy_trial(text):
    def replace_once(old, new):
        nonlocal text
        if text.count(old) != 1:
            raise ValueError('Copy trial source anchor changed: ' + old[:80])
        text = text.replace(old, new, 1)

    replace_once('#include "src/OfeRgbTileCopy.h"', '#include "src/OfeRgbTileCopy.h"\n'
                 '#include "src/RgbTrialTileCopy.h"')
    replace_once('static void lvgl_flush_cb(lv_display_t* disp, const lv_area_t* area, uint8_t* px_map) {', '''
static bool rgb_trial_bulk_copy = true;
static uint64_t rgb_trial_copy_us = 0;
static uint32_t rgb_trial_copy_tiles = 0, rgb_trial_copy_max_us = 0;

static void rgb_trial_copy_report() {
  Serial.printf("RGB COPY: mode=%s tiles=%u exclusive=%.2f ms/frame avg=%.2f ms/tile max=%.2f ms; excludes sync wait/repair\\n",
    rgb_trial_bulk_copy ? "bulk" : "direct", (unsigned)rgb_trial_copy_tiles,
    perf_frames ? rgb_trial_copy_us / (1000.0 * perf_frames) : 0.0,
    rgb_trial_copy_tiles ? rgb_trial_copy_us / (1000.0 * rgb_trial_copy_tiles) : 0.0,
    rgb_trial_copy_max_us / 1000.0);
}

static void lvgl_flush_cb(lv_display_t* disp, const lv_area_t* area, uint8_t* px_map) {'''.lstrip())
    replace_once('    copy_rgb565_180_internal_direct(fb, pixels, dst_x, dst_y, w, h, xor_mask);', '''
    const uint32_t copy_start = micros();
    if (rgb_trial_bulk_copy) {
      ofe_rgb_trial::copy180Bulk(fb, DISPLAY_RGB_WIDTH, DISPLAY_RGB_HEIGHT,
        reinterpret_cast<uint16_t*>(px_map), dst_x, dst_y, w, h, xor_mask,
        rotate_rgb565_180_inplace);
    } else {
      copy_rgb565_180_internal_direct(fb, pixels, dst_x, dst_y, w, h, xor_mask);
    }
    const uint32_t copy_elapsed = micros() - copy_start;
    rgb_trial_copy_us += copy_elapsed;
    ++rgb_trial_copy_tiles;
    if (copy_elapsed > rgb_trial_copy_max_us) rgb_trial_copy_max_us = copy_elapsed;'''.strip('\n'))
    replace_once('static void display_benchmark_reset_counters(uint32_t now) {',
                 'static void display_benchmark_reset_counters(uint32_t now) {\n'
                 '  rgb_trial_copy_us = 0;\n  rgb_trial_copy_tiles = 0;\n  rgb_trial_copy_max_us = 0;')
    replace_once('  gfx->syncReport();', '  gfx->syncReport();\n  rgb_trial_copy_report();')
    replace_once('    !strcmp(command, "perf") || !strcmp(command, "qspibench") || !strcmp(command, "qspi");',
                 '    !strcmp(command, "perf") || !strcmp(command, "qspibench") || !strcmp(command, "qspi") ||\n'
                 '    !strcmp(command, "rgbcopy") || !strncmp(command, "rgbcopy ", 8);')
    replace_once('  else if (!strcmp(command, "perf")) serial_cli_print_perf();', '''
  else if (!strcmp(command, "perf")) serial_cli_print_perf();
  else if (!strcmp(command, "rgbcopy") || !strncmp(command, "rgbcopy ", 8)) {
    const char* argument = command + 7;
    while (*argument == ' ' || *argument == '\\t') ++argument;
    if (*argument) {
      if (strcmp(argument, "bulk") && strcmp(argument, "direct")) {
        debug_println("Usage: rgbcopy [bulk|direct]; run System > Benchmark after selecting");
        return;
      }
      if (display_benchmark.active || fw_update_active || status.update_active) {
        debug_println("RGB COPY: finish benchmark/update before changing mode");
        return;
      }
      rgb_trial_bulk_copy = !strcmp(argument, "bulk");
    }
    debug_printf("RGB COPY selection=%s (RAM only); synchronization unchanged\\n",
      rgb_trial_bulk_copy ? "bulk" : "direct");
  }'''.strip('\n'))
    replace_once('  serial_console_begin();', '  serial_console_begin();\n'
                 '  Serial.println("RGB COPY TRIAL: default bulk; CLI rgbcopy bulk|direct; no extra buffer");')
    return text


def patch_pipeline_trial(text):
    def replace_once(old, new):
        nonlocal text
        if text.count(old) != 1:
            raise ValueError('Pipeline trial source anchor changed: ' + old[:80])
        text = text.replace(old, new, 1)

    replace_once('#include <Arduino.h>', '#define OFE_RGB_PIPELINED_SYNC 1\n#include <Arduino.h>')
    replace_once('static bool rgb_trial_bulk_copy = true;', 'static bool rgb_trial_bulk_copy = false;')
    replace_once('RGB COPY TRIAL: default bulk;', 'RGB COPY TRIAL: default direct;')
    start = text.index('class OfeEspLcdRgbDisplay : public Arduino_GFX {')
    end = text.index('static OfeEspLcdRgbDisplay* gfx', start)
    driver = text[start:end]
    anchor = '  uint16_t* getFramebuffer() const { return framebuffer_; }'
    if driver.count(anchor) != 1 or driver.count('    sync_.directDraw(framebuffer_);') != 3:
        raise ValueError('Pipeline framebuffer-write anchors changed')
    driver = driver.replace(anchor, '  uint16_t* getFramebuffer() {\n'
                            '    sync_.acquire(framebuffer_);\n    return framebuffer_;\n  }', 1)
    driver = driver.replace('    sync_.directDraw(framebuffer_);',
                            '    sync_.directDraw(framebuffer_);\n    if (!framebuffer_) return;')
    anchor = '    if (framebuffer_ && force_flush) {\n'
    if driver.count(anchor) != 1:
        raise ValueError('Pipeline full-flush anchor changed')
    driver = driver.replace(anchor, anchor + '      sync_.directDraw(framebuffer_);\n'
                            '      if (!framebuffer_) return;\n', 1)
    anchor = '  void syncResetStatistics() { sync_.resetStatistics(); }'
    if driver.count(anchor) != 1:
        raise ValueError('Pipeline driver API anchor changed')
    driver = driver.replace(anchor, anchor + '\n'
                            '  bool syncDrain() { return sync_.acquire(framebuffer_); }\n'
                            '  bool setPipelined(bool enabled) { return sync_.setPipelined(enabled, framebuffer_); }\n'
                            '  bool pipelined() const { return sync_.pipelined(); }', 1)
    text = text[:start] + driver + text[end:]
    replace_once('  if (!display_benchmark.active) return;\n  display_benchmark.active = false;',
                 '  if (!display_benchmark.active) return;\n'
                 '  if (!gfx->syncDrain()) {\n    display_benchmark.active = false;\n'
                 '    Serial.println("DISPLAY BENCHMARK INVALID: RGB handoff failed");\n    return;\n  }\n'
                 '  now = millis();\n  display_benchmark.active = false;')
    replace_once('  if (!status.developer_mode || !ui_benchmark_list) return;',
                 '  if (!status.developer_mode || !ui_benchmark_list) return;\n'
                 '  if (!gfx->syncDrain()) return;')
    replace_once('    !strcmp(command, "rgbcopy") || !strncmp(command, "rgbcopy ", 8);',
                 '    !strcmp(command, "rgbcopy") || !strncmp(command, "rgbcopy ", 8) ||\n'
                 '    !strcmp(command, "rgbpipeline") || !strncmp(command, "rgbpipeline ", 12);')
    anchor = '  else if (!strcmp(command, "rgbcopy") || !strncmp(command, "rgbcopy ", 8)) {'
    replace_once(anchor, '''
  else if (!strcmp(command, "rgbpipeline") || !strncmp(command, "rgbpipeline ", 12)) {
    const char* argument = command + 11;
    while (*argument == ' ' || *argument == '\\t') ++argument;
    if (*argument) {
      if (strcmp(argument, "overlap") && strcmp(argument, "sync")) {
        debug_println("Usage: rgbpipeline [overlap|sync]; run System > Benchmark after selecting");
        return;
      }
      if (display_benchmark.active || fw_update_active || status.update_active) {
        debug_println("RGB PIPELINE: finish benchmark/update before changing mode");
        return;
      }
      if (!gfx->setPipelined(!strcmp(argument, "overlap"))) {
        debug_println("RGB PIPELINE: framebuffer acquisition failed; no mode change");
        return;
      }
    }
    debug_printf("RGB PIPELINE selection=%s (RAM only); confirmed handoff required before framebuffer writes\\n",
      gfx->pipelined() ? "overlap" : "sync");
  }
'''.lstrip() + anchor)
    replace_once('  serial_console_begin();', '  serial_console_begin();\n'
                 '  Serial.println("RGB PIPELINE TRIAL: default overlap; CLI rgbpipeline overlap|sync; direct copy");')
    return text


def patch_source(text, font_cache=False, page_flip=False, deferred=False, scheduled=False, copy_trial=False, pipeline=False):
    anchor = '#include <Arduino.h>'
    if text.count(anchor) != 1:
        raise ValueError('Production include anchor changed')
    if font_cache:
        # This switch belongs only to the sketch/header fast path. Keep global
        # compiler options identical so all already-built LVGL objects are reused.
        text = text.replace(anchor, '#define OFE_RGB_FONT_CACHE 1\n' + anchor, 1)
    if deferred:
        text = text.replace(anchor, '#define OFE_RGB_DEFERRED_SYNC 1\n' + anchor, 1)
    if scheduled:
        text = text.replace(anchor, '#define OFE_RGB_SCHEDULED_SYNC 1\n' + anchor, 1)
    text = text.replace(anchor, anchor + '''
#if !defined(CONFIG_SPIRAM_SPEED_80M) || CONFIG_SPIRAM_SPEED != 80 || \
    !defined(CONFIG_ESPTOOLPY_FLASHFREQ_80M)
#error "RGB render trial requires the normal 80 MHz PSRAM/Flash SDK"
#endif
''', 1)
    text, count = re.subn(r'(#define OFE_MODULE_FW_PATCH )(\d+)',
                         lambda m: m[1] + str(int(m[2]) + (9 if pipeline else 8 if copy_trial else 7 if scheduled else 6 if deferred else 5 if page_flip else 4 if font_cache else 3)), text, count=1)
    if count != 1:
        raise ValueError('Production version anchor changed')
    anchor = '#define OFE_MODULE_FW_SUFFIX "RC-Diag"'
    if text.count(anchor) != 1:
        raise ValueError('Diagnostic suffix anchor changed')
    suffix = 'RC-PipelineTrial' if pipeline else 'RC-CopyTrial' if copy_trial else 'RC-ScheduleTrial' if scheduled else 'RC-DeferredTrial' if deferred else 'RC-SyncTrial' if page_flip else 'RC-FontTrial' if font_cache else 'RC-RenderTrial'
    if scheduled:
        guard = '#if OFE_RGB_RENDER_DIAGNOSTICS\n' + anchor
        if text.count(guard) != 1:
            raise ValueError('Trial version conditional anchor changed')
        text = text.replace(guard,
                            '#if OFE_RGB_RENDER_DIAGNOSTICS || (defined(OFE_RGB_SCHEDULED_SYNC) && OFE_RGB_SCHEDULED_SYNC)\n' + anchor, 1)
    text = text.replace(anchor, '#define OFE_MODULE_FW_SUFFIX "' + suffix + '"', 1)
    anchor = '  serial_console_begin();'
    if text.count(anchor) != 1:
        raise ValueError('Serial startup anchor changed')
    text = text.replace(anchor, anchor + '\n  Serial.println("RGB RENDER TRIAL: PSRAM/Flash=80 MHz; '
                        'PARTIAL B40; rotation=180; bounce=10; PCLK=16 MHz; benchmark profiling");', 1)
    text = patch_page_flip(text, deferred) if page_flip else text
    if scheduled:
        # With the detailed profiler off, the normal benchmark start owns the
        # complete measurement window; the profiler-start branch is compiled out.
        start = text.index('static void display_benchmark_start_event(lv_event_t*) {')
        end = text.index('static void display_benchmark_back_event', start)
        section = text[start:end]
        if section.count('  display_benchmark_reset_counters(now);') != 1:
            raise ValueError('Benchmark start source anchor changed')
        section = section.replace('  display_benchmark_reset_counters(now);',
                                  '  display_benchmark_reset_counters(now);\n  gfx->syncResetStatistics();', 1)
        text = text[:start] + section + text[end:]
        text = text.replace('PCLK=16 MHz; benchmark profiling',
                            'PCLK=16 MHz; IRQ wake; detailed profiler OFF', 1)
    text = patch_copy_trial(text) if copy_trial else text
    return patch_pipeline_trial(text) if pipeline else text


def generated_files(font_cache=False, page_flip=False, deferred=False, scheduled=False, copy_trial=False, pipeline=False):
    copy_trial = copy_trial or pipeline
    scheduled = scheduled or copy_trial
    deferred = deferred or scheduled
    page_flip = page_flip or deferred
    font_cache = font_cache or page_flip
    files = {}
    for source in sorted(list(PRODUCTION.iterdir()) + list((PRODUCTION / 'src').rglob('*'))):
        relative = source.relative_to(PRODUCTION)
        if (not source.is_file() or source.is_symlink() or
                any(p in ('build', '__pycache__') for p in relative.parts) or
                'privateconfig' in source.name.lower() or source.name in PRODUCTION_ONLY_HEADERS or
                source.suffix.lower() not in ('.ino', '.h', '.c', '.cpp', '.csv')):
            continue
        name, data = relative.as_posix(), legacy_input(PRODUCTION, relative)
        if name == 'DisplayModule_800x480.ino':
            name, data = 'DisplayRgbRenderTrial.ino', patch_source(data.decode('utf-8-sig'), font_cache, page_flip, deferred, scheduled, copy_trial, pipeline).encode()
        files[name] = data
    files['SproutIcon.h'] = (PRODUCTION.parent / 'DisplayModule_320x480/SproutIcon.h').read_bytes()
    if page_flip:
        for name in ('RgbTrialDirtyRows.h', 'RgbTrialPageFlip.h'):
            files['src/' + name] = (Path(__file__).parent / name).read_bytes()
    if deferred:
        files['src/RgbTrialDeferredRows.h'] = (Path(__file__).parent / 'RgbTrialDeferredRows.h').read_bytes()
    if copy_trial:
        files['src/RgbTrialTileCopy.h'] = (Path(__file__).parent / 'RgbTrialTileCopy.h').read_bytes()
    options = files['build_opt.h'].decode()
    options = re.sub(r'(?m)^-DOFE_RGB_RENDER_DIAGNOSTICS=\d+\s*$', '', options)
    diagnostics = 0 if scheduled else 1
    files['build_opt.h'] = (options + '\n-DOFE_RGB_RENDER_DIAGNOSTICS=' + str(diagnostics) + '\n-DDISPLAY_ROTATION=2\n'
                           '-DDISPLAY_RGB_PCLK_HZ=16000000\n-DLVGL_DRAW_BUFFER_LINES_FAST=40\n'
                           '-DDISPLAY_RGB_BOUNCE_BUFFER_LINES=10\n').encode()
    manifest = {'experimental': True, 'flashed': False, 'purpose': 'measure, not a speed improvement',
                'font_cache': font_cache,
                'page_flip': page_flip,
                'deferred': deferred,
                'scheduled': scheduled, 'detailed_profiling': not scheduled, 'copy_trial': copy_trial, 'pipeline': pipeline,
                'source_sha256': digest(legacy_input(PRODUCTION, 'DisplayModule_800x480.ino')),
                'files_sha256': {name: digest(data) for name, data in files.items()}}
    files['render-trial-manifest.json'] = (json.dumps(manifest, indent=2) + '\n').encode()
    return files


def prepare(check=False, font_cache=False, page_flip=False, deferred=False, scheduled=False, copy_trial=False, pipeline=False):
    for name, data in generated_files(font_cache, page_flip, deferred, scheduled, copy_trial, pipeline).items():
        path = TRIAL / name
        if check:
            if not path.is_file() or path.read_bytes() != data:
                raise ValueError('Render trial is stale: ' + name)
        elif not path.exists() or path.read_bytes() != data:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
    print('PASS: isolated 80 MHz RGB render trial ' + ('verified' if check else 'prepared'), flush=True)


def build(font_cache=False, page_flip=False, deferred=False, scheduled=False, copy_trial=False, pipeline=False):
    copy_trial = copy_trial or pipeline
    scheduled = scheduled or copy_trial
    deferred = deferred or scheduled
    page_flip = page_flip or deferred
    font_cache = font_cache or page_flip
    cli = Path(os.environ['ProgramFiles']) / 'Arduino IDE/resources/app/lib/backend/resources/arduino-cli.exe'
    runtime = Path.home() / 'Documents/Arduino/ofe-high-performance-sdk'
    config = runtime / 'arduino-cli.yaml'
    if not cli.is_file() or not config.is_file():
        raise ValueError('Existing OFE high-performance SDK / Arduino CLI missing')
    BUILD.mkdir(parents=True, exist_ok=True)
    delivery = (DELIVERY.parent / 'DisplayRgbPipelineTrial' if pipeline else
                DELIVERY.parent / 'DisplayRgbCopyTrial' if copy_trial else
                DELIVERY.parent / 'DisplayRgbScheduleTrial' if scheduled else
                DELIVERY.parent / 'DisplayRgbDeferredTrial' if deferred else
                DELIVERY.parent / ('DisplayRgbSyncTrial' if page_flip else 'DisplayRgbFontTrial') if font_cache else DELIVERY)
    command = [str(cli), 'compile', '--config-file', str(config), '--fqbn',
               'ofe:esp32:ofe800:UploadSpeed=921600', '--jobs', '4', '--build-path', str(BUILD / 'build'),
               '--output-dir', str(delivery), str(TRIAL)]
    log = BUILD / 'build.log'
    print('Building diagnostic image; no flash. Log: ' + str(log), flush=True)
    with log.open('w', encoding='utf-8') as stream:
        result = subprocess.run(command, cwd=ROOT, stdout=stream, stderr=subprocess.STDOUT)
    print('\n'.join(log.read_text(encoding='utf-8', errors='replace').splitlines()[-30:]), flush=True)
    if result.returncode:
        raise SystemExit(result.returncode)
    binary = (delivery / 'DisplayRgbRenderTrial.ino.bin').read_bytes()
    if binary[0] != 0xE9 or int.from_bytes(binary[12:14], 'little') != 9 or len(binary) > 3342336:
        raise ValueError('Invalid S3 application image or partition overflow')
    suffix = b'RC-PipelineTrial;' if pipeline else b'RC-CopyTrial;' if copy_trial else b'RC-ScheduleTrial;' if scheduled else b'RC-DeferredTrial;' if deferred else b'RC-SyncTrial;' if page_flip else b'RC-FontTrial;' if font_cache else b'RC-RenderTrial;'
    markers = [b'target=DISPLAY_800X480;', suffix, b'RGB diagnostic: PSRAM XIP enabled']
    markers += ([b'LVGL render diagnostics: OFF (production build)', b'RGB SCHEDULE:'] if scheduled else
                [b'LVGL DIAG inclusive ms/frame:', b'LVGL render diagnostics: ARMED'])
    for token in markers:
        if token not in binary:
            raise ValueError('Missing diagnostic marker: ' + repr(token))
    if scheduled and b'LVGL render diagnostics: ARMED' in binary:
        raise ValueError('Scheduled trial unexpectedly includes detailed profiling')
    if font_cache and b'LVGL original font cache:' not in binary:
        raise ValueError('Font cache fast path not compiled; check LVGL version/ABI')
    if page_flip and b'RGB SYNC:' not in binary:
        raise ValueError('Page flip trial not compiled')
    if deferred and b'RGB DEFERRED:' not in binary:
        raise ValueError('Deferred page flip trial not compiled')
    if copy_trial and b'RGB COPY: mode=' not in binary:
        raise ValueError('Copy A/B trial not compiled')
    if pipeline and b'RGB PIPELINE: mode=' not in binary:
        raise ValueError('Pipelined handoff trial not compiled')
    shutil.copy2(runtime / 'ide-platform/tools/partitions/boot_app0.bin', delivery / 'boot_app0.bin')
    record = {'experimental': True, 'hardware_verified': False, 'purpose': 'benchmark profiling only',
              'psram_mhz': 80, 'flash_mhz': 80, 'rotation_degrees': 180, 'draw_lines': 40,
              'bounce_lines': 10, 'pclk_hz': 16000000,
              'font_cache': font_cache,
              'page_flip': page_flip,
              'deferred': deferred,
              'scheduled': scheduled, 'detailed_profiling': not scheduled, 'copy_trial': copy_trial, 'pipeline': pipeline,
              'files': {p.name: digest(p.read_bytes()) for p in delivery.iterdir()
                        if p.suffix in ('.bin', '.elf')}}
    (delivery / 'build-verification.json').write_text(json.dumps(record, indent=2) + '\n')
    print('PASS: complete diagnostic image linked; SHA256 ' + digest(binary), flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    actions = parser.add_mutually_exclusive_group()
    actions.add_argument('--check', action='store_true')
    actions.add_argument('--build', action='store_true')
    parser.add_argument('--font-cache', action='store_true', help='A/B trial: original glyphs pre-expanded in PSRAM')
    parser.add_argument('--page-flip', action='store_true', help='A/B trial: double PSRAM framebuffer with bounce-boundary handoff')
    parser.add_argument('--deferred', action='store_true', help='A/B trial: repair only stale pixels not redrawn by the current refresh')
    parser.add_argument('--scheduled', action='store_true', help='Normal-speed trial: IRQ wake and overlapped bookkeeping, detailed profiler OFF')
    parser.add_argument('--copy-trial', action='store_true', help='Scheduled trial with runtime direct/bulk copy A/B and exclusive copy timings')
    parser.add_argument('--pipeline', action='store_true', help='A/B trial: overlap SRAM rendering with queued framebuffer handoff; direct copy default')
    args = parser.parse_args()
    prepare(args.check, args.font_cache, args.page_flip, args.deferred, args.scheduled, args.copy_trial, args.pipeline)
    if args.build:
        build(args.font_cache, args.page_flip, args.deferred, args.scheduled, args.copy_trial, args.pipeline)
