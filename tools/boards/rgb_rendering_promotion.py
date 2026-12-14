"""Pure source transforms for the confirmed RGB renderer, without trial instrumentation."""
import difflib
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
BASELINES = ROOT / 'tools/benchmarks/baselines/rgb-rendering'


def once(text, old, new):
    if text.count(old) != 1:
        raise ValueError('RGB promotion boundary changed: ' + old[:100])
    return text.replace(old, new, 1)


def remove_cli(text, command):
    pattern = r'(?m)^\s*else if \(!strcmp\(command, "' + command + r'"\) [^\n]*\) \{\n'
    matches = list(re.finditer(pattern, text))
    if len(matches) != 1:
        raise ValueError('RGB CLI boundary changed: ' + command)
    start = matches[0].start()
    end = text.index('\n  }\n', matches[0].end()) + len('\n  }\n')
    return text[:start] + '\n' + text[end:]


def stable_s3_source(trial):
    text = trial
    start = text.index('static bool rgb_trial_bulk_copy =')
    end = text.index('static void lvgl_flush_cb(', start)
    text = text[:start] + text[end:]
    start = text.index('    const uint32_t copy_start = micros();', text.index('static void lvgl_flush_cb('))
    end = text.index('    if (copy_elapsed > rgb_trial_copy_max_us) rgb_trial_copy_max_us = copy_elapsed;', start)
    end += len('    if (copy_elapsed > rgb_trial_copy_max_us) rgb_trial_copy_max_us = copy_elapsed;')
    text = text[:start] + '    copy_rgb565_180_internal_direct(fb, pixels, dst_x, dst_y, w, h, xor_mask);' + text[end:]
    for command in ('rgbpipeline', 'rgbcopy'):
        text = remove_cli(text, command)
    start = text.index('  const bool ui_diagnostic =')
    end = text.index('  OfeDisplayGuiTask::DiagnosticLock', start)
    text = text[:start] + '''  const bool ui_diagnostic = !strcmp(command, "status") || !strcmp(command, "heap") ||
    !strcmp(command, "perf") || !strcmp(command, "qspibench") || !strcmp(command, "qspi");
''' + text[end:]
    text = re.sub(r'(?m)^.*(?:rgb_trial_copy_|rgb_trial_bulk_copy|gfx->syncReport\(\)|gfx->syncResetStatistics\(\)).*\n', '', text)
    text = re.sub(r'(?m)^.*Serial.println\("RGB (?:RENDER|COPY|PIPELINE) TRIAL:.*\n', '', text)
    text = text.replace('#include "src/RgbTrialTileCopy.h"\n', '')
    text = text.replace('RgbTrialPageFlip', 'OfeRgbFrameSync')
    text = text.replace('  void syncReport() const { sync_.report(); }\n', '')
    text = text.replace('  void syncResetStatistics() { sync_.resetStatistics(); }\n', '')
    text = text.replace('  bool setPipelined(bool enabled) { return sync_.setPipelined(enabled, framebuffer_); }\n', '')
    text = text.replace('  bool pipelined() const { return sync_.pipelined(); }\n', '')
    text = once(text, '#define OFE_MODULE_FW_PATCH 76', '#define OFE_MODULE_FW_PATCH 77')
    start = text.index('#if OFE_RGB_RENDER_DIAGNOSTICS || (defined(OFE_RGB_SCHEDULED_SYNC)')
    end = text.index('#define OFE_MODULE_FW_VERSION', start)
    text = text[:start] + '#define OFE_MODULE_FW_SUFFIX "RC"\n' + text[end:]
    text = text.replace('Experimental double-buffer topology (PARTIAL + explicit handoff)',
                        'Synchronized double-buffer topology (PARTIAL + explicit handoff)')
    text = text.replace('one full RGB565 framebuffer in PSRAM', 'two full RGB565 framebuffers in PSRAM')
    text = text.replace('RGB render trial requires', 'RGB renderer requires')
    if any(token in text for token in ('RgbTrial', 'rgb_trial_', 'RC-PipelineTrial', 'RGB COPY TRIAL')):
        raise ValueError('Trial instrumentation remains in S3 source')
    return text


def stable_headers():
    names = {'RgbTrialPageFlip': 'OfeRgbFrameSync', 'RgbTrialDirtyRows': 'OfeRgbDirtyRows',
             'RgbTrialDeferredRows': 'OfeRgbDeferredRows'}
    files = {}
    for old, new in names.items():
        text = (ROOT / 'tools/benchmarks' / (old + '.h')).read_text()
        for before, after in names.items():
            text = text.replace(before, after)
        text = text.replace('rgb_trial_', 'ofe_rgb_').replace('RGB trial', 'RGB renderer')
        text = text.replace('RgbTrialFrameEvents', 'OfeRgbFrameEvents')
        if old == 'RgbTrialPageFlip':
            start = text.index('  void report() const {')
            end = text.index(' private:', start)
            text = text[:start] + text[end:]
            text = text.replace('    mirror_bytes_ += dirty_.copy(front_, back);', '    dirty_.copy(front_, back);')
            text = text.replace('    const auto stats = deferred_.repair(back, front_);', '    deferred_.repair(back, front_);')
            text = re.sub(r'(?m)^.*\b(?:flips_|failures_|wait_us_|mirror_us_|mirror_bytes_|skipped_bytes_|bookkeeping_us_|blocked_wait_us_|submit_us_)\b.*\n', '', text)
            text = re.sub(r'(?m)^\s*const uint32_t (?:start|waited|blocking_start|copy_start) = [^;]+;\n', '\n', text)
            text = re.sub(r'(?m)^#if[^\n]*\n\s*#endif\n', '', text)
            text = re.sub(r'\n{3,}', '\n\n', text)
        files[new + '.h'] = text
    tile = (ROOT / 'tools/benchmarks/RgbTrialTileCopy.h').read_text()
    tile = tile[:tile.index('// Only for LVGL PARTIAL tiles')]
    files['OfeRgbTileTransfer.h'] = tile.replace('namespace ofe_rgb_trial', 'namespace ofe_rgb') + '\n} // namespace ofe_rgb\n'
    return files


def p4_rendering(source, panel):
    source = once(source, '#include <lvgl.h>', '#include <lvgl.h>\n#include "src/OfeP4FillSelector.h"\nstatic OfeP4FillSelector p4_fill_selector;')
    source = once(source, '  lv_init();', '  lv_init();\n  if (!p4_fill_selector.install()) debug_println("P4 fill selection unavailable; original renderer retained");')
    source = once(source, '#define DISPLAY_LVGL_HANDLER_INTERVAL_MS 5', '#define DISPLAY_LVGL_HANDLER_INTERVAL_MS 2')
    source = once(source, 'static uint32_t lvgl_last_handler_ms = 0;',
                  'static uint32_t lvgl_last_handler_ms = 0;\nstatic uint32_t lvgl_handler_wait_ms = DISPLAY_LVGL_HANDLER_INTERVAL_MS;')
    source = once(source, '(uint32_t)(lvgl_now - lvgl_last_handler_ms) >= DISPLAY_LVGL_HANDLER_INTERVAL_MS',
                  '(uint32_t)(lvgl_now - lvgl_last_handler_ms) >= lvgl_handler_wait_ms')
    source = once(source, '      lvgl_timer_handler_profiled();\n      lvgl_flush_canvas_if_dirty(fw_update_active);',
                  '      const uint32_t next_ms = lvgl_timer_handler_profiled();\n'
                  '      lvgl_handler_wait_ms = next_ms == 0 ? 1U :\n'
                  '          (next_ms < DISPLAY_LVGL_HANDLER_INTERVAL_MS ? next_ms : DISPLAY_LVGL_HANDLER_INTERVAL_MS);\n'
                  '      lvgl_flush_canvas_if_dirty(fw_update_active);')
    source = source.replace('LVGL_DRAW_BUFFER_LINES_FAST, 44, 40, 36, 32, 28, 24, 20, 16, 12, 8',
                            'LVGL_DRAW_BUFFER_LINES_FAST, 56, 52, 48, 44, 40, 36, 32, 28, 24, 20, 16, 12, 8')
    source = once(source, '    const uint32_t pixels_try = screen_w * lines_try[i];',
                  '    if (i && lines_try[i] >= LVGL_DRAW_BUFFER_LINES_FAST) continue;\n    const uint32_t pixels_try = screen_w * lines_try[i];')
    source = once(source, '      const uint32_t pixels_try = screen_w * draw_buf_lines_try[i];',
                  '      if (i && draw_buf_lines_try[i] >= LVGL_DRAW_BUFFER_LINES_FAST) continue;\n      const uint32_t pixels_try = screen_w * draw_buf_lines_try[i];')
    source = once(source, '#include "src/OfeRgbTileCopy.h"', '#include "src/OfeRgbTileCopy.h"\n#include "src/OfeRgbTileTransfer.h"')
    source = once(source, '  const uint16_t* pixels = reinterpret_cast<const uint16_t*>(px_map);', '''  const uint16_t* pixels = reinterpret_cast<const uint16_t*>(px_map);
#if DISPLAY_LVGL_FULL_REFRESH
#error "Synchronized P4 rendering requires PARTIAL SRAM tiles"
#endif
#if DISPLAY_ROTATION == 0
  {
    uint16_t* fb = gfx->getFramebuffer();
    if (!ofe_rgb::copy0Direct(fb, DISPLAY_RGB_WIDTH, DISPLAY_RGB_HEIGHT,
          pixels, area->x1, area->y1, w, h, DISPLAY_RGB_INVERT_COLORS ? 0xFFFFU : 0U)) {
      debug_println("P4 RGB: invalid tile; no framebuffer write");
      lv_display_flush_ready(disp);
      return;
    }
    gfx->syncTile(area->x1, area->y1, w, h, lv_display_flush_is_last(disp));
    const uint32_t elapsed_us = micros() - flush_start_us;
    ++perf_flush_calls;
    perf_pixels += (uint64_t)w * h;
    perf_flush_us += elapsed_us;
    if (elapsed_us > perf_flush_max_us) perf_flush_max_us = elapsed_us;
    if (lv_display_flush_is_last(disp)) ++perf_frames;
    lv_display_flush_ready(disp);
    return;
  }
#elif DISPLAY_ROTATION != 2
#error "Synchronized P4 rendering supports normal or 180-degree orientation"
#endif
''')
    panel = once(panel, '''    uint16_t* dst = first;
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
    panel = 'static void debug_printf(const char* fmt, ...);\n#define OFE_RGB_SYNC_PRINTF debug_printf\n#include "OfeRgbFrameSync.h"\n' + panel
    return source, panel


def patch(relative, desired):
    path = ROOT / relative
    old = path.read_text(encoding='utf-8') if path.exists() else None
    if old == desired:
        return ''
    if old is None:
        return '*** Add File: ' + path.as_posix() + '\n' + ''.join('+' + line + '\n' for line in desired.splitlines())
    lines = list(difflib.unified_diff(old.splitlines(True), desired.splitlines(True), n=3))[2:]
    return '*** Update File: ' + path.as_posix() + '\n' + ''.join('@@\n' if line.startswith('@@') else line for line in lines)


if __name__ == '__main__':
    import argparse
    import hashlib
    import json
    import shutil
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--freeze', action='store_true')
    parser.add_argument('--s3-patch', action='store_true')
    parser.add_argument('--header')
    parser.add_argument('--p4-summary', action='store_true')
    parser.add_argument('--p4-patch')
    args = parser.parse_args()
    if args.freeze:
        records = {}
        for folder, names in (
            ('DisplayModule_800x480', ('DisplayModule_800x480.ino', 'build_opt.h')),
            ('DisplayModule_P4_800x480', ('DisplayModule_P4_800x480.ino', 'src/OfeP4RgbDisplay.h', 'build_opt.h')),
        ):
            for name in names:
                original = ROOT / 'Module' / folder / name
                archived = BASELINES / folder / name
                if archived.exists() and archived.read_bytes() != original.read_bytes():
                    raise ValueError('Refusing to overwrite an existing legacy baseline: ' + str(archived))
                archived.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(original, archived)
                records[folder + '/' + name] = hashlib.sha256(archived.read_bytes()).hexdigest()
        (BASELINES / 'sha256.json').write_text(json.dumps(records, indent=2) + '\n')
        print('PASS: five byte-identical legacy inputs archived; normal and test firmware untouched')
    elif args.s3_patch:
        import sys
        sys.path.insert(0, str(ROOT))
        from tools.benchmarks import prepare_rgb_render_trial
        source = prepare_rgb_render_trial.generated_files(pipeline=True)['DisplayRgbRenderTrial.ino'].decode()
        if '#define OFE_MODULE_FW_PATCH 76' not in source:
            raise ValueError('Expected the confirmed S3 1.4.76 pipeline source')
        promoted = stable_s3_source(source)
        relative = 'Module/DisplayModule_800x480/DisplayModule_800x480.ino'
        current = (ROOT / relative).read_text(encoding='utf-8')
        legacy = (BASELINES / 'DisplayModule_800x480/DisplayModule_800x480.ino').read_text(encoding='utf-8')
        if current not in (legacy, promoted):
            raise ValueError('Normal S3 source has additional edits; refusing to replace them with a legacy promotion')
        print('*** Begin Patch\n' + patch(relative, promoted) + '*** End Patch')
    elif args.header:
        headers = stable_headers()
        if args.header not in headers:
            raise ValueError('Unknown production header')
        result = ''
        for folder in ('DisplayModule_800x480', 'DisplayModule_P4_800x480'):
            result += patch('Module/' + folder + '/src/' + args.header, headers[args.header])
        print('*** Begin Patch\n' + result + '*** End Patch')
    elif args.p4_summary or args.p4_patch:
        import runpy
        generated = runpy.run_path(str(Path(__file__).with_name('prepare_elecrow_p4.py')))['generated_files']()
        folder = ROOT / 'Module/DisplayModule_P4_800x480'
        if args.p4_summary:
            print(json.dumps([name for name, data in generated.items()
                              if not (folder / name).exists() or (folder / name).read_bytes() != data]))
        else:
            print('*** Begin Patch\n' + patch('Module/DisplayModule_P4_800x480/' + args.p4_patch,
                                              generated[args.p4_patch].decode('utf-8')) + '*** End Patch')
