"""Generate an isolated RGB DIRECT/page-flip trial; never edit production or NVS."""
import argparse
import hashlib
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PRODUCTION = ROOT / 'Module/DisplayModule_800x480'
TRIAL = Path(__file__).resolve().parent / 'DisplayRgbDirectTrial'
MANIFEST = 'direct-trial-manifest.json'


def replace_once(text, old, new):
    if text.count(old) != 1:
        raise ValueError('Production source changed; review DIRECT trial anchor: ' + old[:80])
    return text.replace(old, new, 1)


def patch_source(text):
    text = replace_once(text, '#include <esp_lcd_panel_rgb.h>',
                        '#include <esp_lcd_panel_rgb.h>\n#include "src/OfeRgbDirectSwap.h"\n'
                        'static DRAM_ATTR OfeRgbDirectSwap rgb_direct_swap;\n'
                        'static_assert(DISPLAY_GUI_TASK_CORE == 1, "DIRECT trial requires GUI core 1");')
    text = re.sub(r'(#define OFE_MODULE_FW_PATCH )(\d+)', lambda m: m[1] + str(int(m[2]) + 1), text, count=1)
    text = replace_once(text, '#if OFE_RGB_RENDER_DIAGNOSTICS\n#define OFE_MODULE_FW_SUFFIX "RC-Diag"',
                        '#if defined(OFE_RGB_DIRECT_TRIAL) && OFE_RGB_DIRECT_TRIAL\n'
                        '#define OFE_MODULE_FW_SUFFIX "RC-DirectTrial"\n'
                        '#elif OFE_RGB_RENDER_DIAGNOSTICS\n#define OFE_MODULE_FW_SUFFIX "RC-Diag"')
    text = replace_once(text, '.num_fbs = 1,', '.num_fbs = 2,')
    text = replace_once(text, '    err = esp_lcd_panel_reset(panel_);',
                        '    err = rgb_direct_swap.begin(panel_, DISPLAY_RGB_WIDTH, DISPLAY_RGB_HEIGHT);\n'
                        '    if (err != ESP_OK) {\n'
                        '      Serial.printf("DIRECT trial initialization failed: 0x%X\\n", (unsigned)err);\n'
                        '      esp_lcd_panel_del(panel_); panel_ = nullptr; return false;\n'
                        '    }\n\n    err = esp_lcd_panel_reset(panel_);')
    text = replace_once(text, 'RGB panel: single PSRAM framebuffer=%p (%u bytes),',
                        'RGB DIRECT TRIAL: front=%p (%u bytes each, two PSRAM framebuffers),')
    # Keep the application, GPIO wiring and panel timing exactly as production.
    start = text.index('static void reserve_lvgl_draw_buffer_early(uint32_t screen_w) {')
    end = text.index('static void prepare_large_lvgl_tiles(', start)
    text = text[:start] + ('static void reserve_lvgl_draw_buffer_early(uint32_t screen_w) {\n'
                           '  (void)screen_w; // The panel owns both full draw buffers.\n}\n\n') + text[end:]
    start = text.index('  const uint16_t draw_buf_lines_try[] = {', text.index('static void lvgl_init_ui() {'))
    end = text.index('  lvgl_disp = lv_display_create(screen_w, screen_h);', start)
    text = text[:start] + '''  lvgl_buf_pixels = screen_w * screen_h;
  lvgl_buf_bytes = lvgl_buf_pixels * sizeof(uint16_t);
  // The driver starts on buffer 0; LVGL must first draw into hidden buffer 1.
  lvgl_draw_buf = static_cast<uint8_t*>(rgb_direct_swap.buffer(1));
  lvgl_draw_buf_psram = true;
  if (!lvgl_draw_buf || !rgb_direct_swap.buffer(0)) {
    Serial.println("DIRECT trial: panel framebuffers unavailable");
    return;
  }
  Serial.printf("LVGL DIRECT TRIAL: two panel buffers, %u bytes each; rotation=0; no SRAM tile\\n",
                (unsigned)lvgl_buf_bytes);

''' + text[end:]
    text = replace_once(text,
        '  lv_display_set_buffers(lvgl_disp, lvgl_draw_buf, NULL, lvgl_buf_bytes, DISPLAY_LVGL_FULL_REFRESH ? LV_DISPLAY_RENDER_MODE_FULL : LV_DISPLAY_RENDER_MODE_PARTIAL);',
        '  lv_display_set_buffers(lvgl_disp, lvgl_draw_buf, rgb_direct_swap.buffer(0), lvgl_buf_bytes, LV_DISPLAY_RENDER_MODE_DIRECT);')
    start = text.index('static void lvgl_flush_cb(lv_display_t* disp, const lv_area_t* area, uint8_t* px_map) {')
    end = text.index('\n}\n', start) + 2
    text = text[:start] + '''static void lvgl_flush_cb(lv_display_t* disp, const lv_area_t* area, uint8_t* px_map) {
  const uint32_t started = micros();
  const bool last = lv_display_flush_is_last(disp);
  if (last) {
    const esp_err_t err = rgb_direct_swap.present(px_map);
    if (err != ESP_OK) {
      Serial.printf("DIRECT TRIAL STOP: swap failed 0x%X; no unsafe flush-ready; restarting\\n", (unsigned)err);
      delay(50);
      ESP.restart();
      while (true) delay(1000);
    }
    ++perf_frames;
  }
  const uint32_t elapsed = micros() - started;
  ++perf_flush_calls;
  perf_pixels += (uint64_t)lv_area_get_width(area) * (uint64_t)lv_area_get_height(area);
  perf_flush_us += elapsed;
  if (elapsed > perf_flush_max_us) perf_flush_max_us = elapsed;
  lv_display_flush_ready(disp);
}''' + text[end:]
    text = replace_once(text, '  perf_window_ms = now_ms;\n  perf_frames = 0;',
        '  Serial.printf("RGB DIRECT: swaps=%u timeouts=%u wait-max=%u us\\n",\n'
        '    (unsigned)rgb_direct_swap.swaps(), (unsigned)rgb_direct_swap.timeouts(),\n'
        '    (unsigned)rgb_direct_swap.maxWaitUs());\n\n  perf_window_ms = now_ms;\n  perf_frames = 0;')
    text = replace_once(text, 'SYNCFIX-v20 JC8048W550 BOUNCE8 PROFILER-LIGHT LIVE-HOME-MODULES,',
                        'DIRECT-TRIAL JC8048W550 rotation=0 two panel buffers,')
    text = replace_once(text, 'DISPLAY_LVGL_FULL_REFRESH ? "full" : "partial",', '"DIRECT",')
    return text


def generated_files():
    outputs = {}
    sources = list(PRODUCTION.iterdir()) + list((PRODUCTION / 'src').rglob('*'))
    for source in sorted(sources):
        relative = source.relative_to(PRODUCTION)
        if not source.is_file() or source.is_symlink() or any(p in ('build', '__pycache__') for p in relative.parts):
            continue
        if 'privateconfig' in source.name.lower() or source.suffix.lower() not in ('.ino', '.h', '.c', '.cpp', '.csv'):
            continue
        name, data = relative.as_posix(), source.read_bytes()
        if name == 'DisplayModule_800x480.ino':
            name, data = 'DisplayRgbDirectTrial.ino', patch_source(data.decode('utf-8-sig')).encode('utf-8')
        outputs[name] = data
    outputs['SproutIcon.h'] = (PRODUCTION.parent / 'DisplayModule_320x480/SproutIcon.h').read_bytes()
    outputs['src/OfeRgbDirectSwap.h'] = (Path(__file__).parent / 'rgb_direct/OfeRgbDirectSwap.h').read_bytes()
    outputs['build_opt.h'] += (b'\n-DOFE_RGB_DIRECT_TRIAL=1\n-DDISPLAY_ROTATION=0\n'
                              b'-DDISPLAY_RGB_PCLK_HZ=16000000\n-DDISPLAY_GUI_TASK_CORE=1\n')
    manifest = {
        'source': PRODUCTION.relative_to(ROOT).as_posix(),
        'source_sha256': hashlib.sha256((PRODUCTION / 'DisplayModule_800x480.ino').read_bytes()).hexdigest(),
        'experimental': True, 'flashed': False,
        'changes': ['DIRECT, two panel-owned PSRAM framebuffers', 'rotation=0, PCLK=16MHz',
                    'frame-buffer-complete handshake on core 1', 'no SRAM LVGL draw tile',
                    'distinct DirectTrial version; original pins/timings/tasks/features retained'],
        'files_sha256': {name: hashlib.sha256(data).hexdigest() for name, data in outputs.items()},
    }
    outputs[MANIFEST] = (json.dumps(manifest, indent=2) + '\n').encode()
    return outputs


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    for name, data in generated_files().items():
        target = TRIAL / name
        if args.check:
            if not target.is_file() or target.read_bytes() != data:
                raise SystemExit('DIRECT trial is stale: ' + name)
        elif not target.exists() or target.read_bytes() != data:
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
    print('PASS: isolated RGB DIRECT trial ' + ('verified' if args.check else 'prepared; production unchanged'))


if __name__ == '__main__':
    main()
