import importlib.util
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location('rgb_render_trial', ROOT / 'tools/benchmarks/prepare_rgb_render_trial.py')
TRIAL = importlib.util.module_from_spec(spec)
spec.loader.exec_module(TRIAL)


class RgbRenderTrialTests(unittest.TestCase):
    def test_isolated_diagnostics_keep_baseline_memory_and_transport(self):
        before = (TRIAL.PRODUCTION / 'DisplayModule_800x480.ino').read_bytes()
        files = TRIAL.generated_files()
        self.assertEqual(before, (TRIAL.PRODUCTION / 'DisplayModule_800x480.ino').read_bytes())
        flags = files['build_opt.h'].decode()
        for flag in ('-DOFE_RGB_RENDER_DIAGNOSTICS=1', '-DDISPLAY_ROTATION=2',
                     '-DDISPLAY_RGB_PCLK_HZ=16000000', '-DLVGL_DRAW_BUFFER_LINES_FAST=40',
                     '-DDISPLAY_RGB_BOUNCE_BUFFER_LINES=10'):
            self.assertIn(flag, flags)
        sketch = files['DisplayRgbRenderTrial.ino'].decode()
        for token in ('#define OFE_MODULE_FW_PATCH 70', 'RC-RenderTrial', 'CONFIG_SPIRAM_SPEED != 80',
                      'CONFIG_ESPTOOLPY_FLASHFREQ_80M', 'LV_DISPLAY_RENDER_MODE_PARTIAL',
                      'render_diagnostics_report(now)', 'ofe_lv_profile_start()'):
            self.assertIn(token, sketch)
        self.assertNotIn('LV_DISPLAY_RENDER_MODE_DIRECT', sketch)
        for name, data in files.items():
            if name.startswith('src/'):
                self.assertEqual(data, (TRIAL.PRODUCTION / name).read_bytes())
        self.assertFalse(any('privateconfig' in name.lower() for name in files))
        self.assertEqual(files['src/OfeDisplayMemory.h'], (TRIAL.PRODUCTION / 'src/OfeDisplayMemory.h').read_bytes())

    def test_source_drift_fails_closed(self):
        with self.assertRaisesRegex(ValueError, 'anchor changed'):
            TRIAL.patch_source('not our sketch')

    def test_font_trial_keeps_libraries_and_memory_policy_identical(self):
        baseline = TRIAL.generated_files()
        cached = TRIAL.generated_files(font_cache=True)
        self.assertEqual(set(baseline), set(cached))
        for name in baseline:
            if name not in ('DisplayRgbRenderTrial.ino', 'render-trial-manifest.json'):
                self.assertEqual(baseline[name], cached[name], name)
        sketch = cached['DisplayRgbRenderTrial.ino'].decode()
        self.assertIn('#define OFE_MODULE_FW_PATCH 71', sketch)
        self.assertIn('RC-FontTrial', sketch)
        self.assertIn('#define OFE_RGB_FONT_CACHE 1', sketch)
        self.assertLess(sketch.index('#define OFE_RGB_FONT_CACHE 1'), sketch.index('#include "src/OfeRgbFontCache.h"'))
        self.assertNotIn('-DOFE_RGB_FONT_CACHE', cached['build_opt.h'].decode())
        self.assertIn('CONFIG_SPIRAM_SPEED != 80', sketch)

    def test_baseline_log_does_not_allow_larger_tiles_with_current_reserve(self):
        free_after_b40 = 111468
        reserve = 104 * 1024
        self.assertGreaterEqual(free_after_b40, reserve)
        self.assertLess(free_after_b40 - (44 - 40) * 800 * 2, reserve)
        self.assertLess(free_after_b40 - (48 - 40) * 800 * 2, reserve)

    def test_sync_trial_retains_tiles_font_and_transport_in_isolation(self):
        normal = TRIAL.generated_files(font_cache=True)
        sync = TRIAL.generated_files(page_flip=True)
        sketch = sync['DisplayRgbRenderTrial.ino'].decode()
        self.assertIn('#define OFE_MODULE_FW_PATCH 72', sketch)
        self.assertIn('RC-SyncTrial', sketch)
        self.assertIn('.num_fbs = 2,', sketch)
        self.assertIn('sync_.attach(panel_)', sketch)
        self.assertIn('get_frame_buffer(panel_, 2, &fb0, &fb1)', sketch)
        self.assertIn('sync_.begin(fb0)', sketch)
        self.assertIn('static_cast<uint16_t*>(fb1)', sketch)
        self.assertIn('gfx->syncTile(DISPLAY_RGB_WIDTH - area->x2 - 1,', sketch)
        self.assertIn('!gfx->getFramebuffer()', sketch)
        self.assertIn('gfx->syncReport()', sketch)
        self.assertIn('LV_DISPLAY_RENDER_MODE_PARTIAL', sketch)
        self.assertNotIn('LV_DISPLAY_RENDER_MODE_DIRECT', sketch)
        self.assertIn('#define OFE_RGB_FONT_CACHE 1', sketch)
        self.assertEqual(normal['build_opt.h'], sync['build_opt.h'])
        for name in normal:
            if name not in ('DisplayRgbRenderTrial.ino', 'render-trial-manifest.json'):
                self.assertEqual(normal[name], sync[name], name)
        self.assertIn('src/RgbTrialPageFlip.h', sync)
        self.assertIn('src/RgbTrialDirtyRows.h', sync)

    def test_deferred_trial_keeps_sync_and_repairs_direct_gfx_before_writes(self):
        sync = TRIAL.generated_files(page_flip=True)
        lazy = TRIAL.generated_files(deferred=True)
        sketch = lazy['DisplayRgbRenderTrial.ino'].decode()
        self.assertIn('#define OFE_MODULE_FW_PATCH 73', sketch)
        self.assertIn('RC-DeferredTrial', sketch)
        self.assertIn('#define OFE_RGB_DEFERRED_SYNC 1', sketch)
        self.assertEqual(sketch.count('sync_.directDraw(framebuffer_);'), 3)
        self.assertIn('gfx->syncResetStatistics();\n    ofe_lv_profile_start();', sketch)
        self.assertIn('.num_fbs = 2,', sketch)
        self.assertIn('LV_DISPLAY_RENDER_MODE_PARTIAL', sketch)
        self.assertEqual(sync['build_opt.h'], lazy['build_opt.h'])
        self.assertIn('src/RgbTrialDeferredRows.h', lazy)
        self.assertIn('heap_caps_malloc', lazy['src/RgbTrialPageFlip.h'].decode())
        self.assertEqual(sync['src/OfeDisplayMemory.h'], lazy['src/OfeDisplayMemory.h'])

    def test_scheduled_trial_disables_detailed_hooks_but_keeps_handoff_and_window(self):
        lazy = TRIAL.generated_files(deferred=True)
        scheduled = TRIAL.generated_files(scheduled=True)
        sketch = scheduled['DisplayRgbRenderTrial.ino'].decode()
        self.assertIn('#define OFE_MODULE_FW_PATCH 74', sketch)
        self.assertIn('RC-ScheduleTrial', sketch)
        self.assertIn('#if OFE_RGB_RENDER_DIAGNOSTICS || (defined(OFE_RGB_SCHEDULED_SYNC) && OFE_RGB_SCHEDULED_SYNC)\n'
                      '#define OFE_MODULE_FW_SUFFIX "RC-ScheduleTrial"', sketch)
        self.assertIn('#define OFE_RGB_SCHEDULED_SYNC 1', sketch)
        self.assertIn('#define OFE_RGB_DEFERRED_SYNC 1', sketch)
        self.assertIn('detailed profiler OFF', sketch)
        start = sketch.index('static void display_benchmark_start_event(lv_event_t*) {')
        end = sketch.index('static void display_benchmark_back_event', start)
        self.assertIn('gfx->syncResetStatistics();', sketch[start:end])
        self.assertEqual(lazy['build_opt.h'].replace(b'DIAGNOSTICS=1', b'DIAGNOSTICS=0'), scheduled['build_opt.h'])
        for token in ('.num_fbs = 2,', 'LV_DISPLAY_RENDER_MODE_PARTIAL', 'CONFIG_SPIRAM_SPEED != 80'):
            self.assertIn(token, sketch)
        self.assertEqual(lazy['src/OfeDisplayGuiTask.h'], scheduled['src/OfeDisplayGuiTask.h'])
        self.assertEqual(lazy['src/OfeDisplayMemory.h'], scheduled['src/OfeDisplayMemory.h'])

    def test_copy_trial_only_changes_tile_copy_and_measures_before_sync(self):
        baseline = TRIAL.generated_files(scheduled=True)
        trial = TRIAL.generated_files(copy_trial=True)
        sketch = trial['DisplayRgbRenderTrial.ino'].decode()
        self.assertIn('#define OFE_MODULE_FW_PATCH 75', sketch)
        self.assertIn('RC-CopyTrial', sketch)
        self.assertIn('static bool rgb_trial_bulk_copy = true;', sketch)
        self.assertIn('ofe_rgb_trial::copy180Bulk', sketch)
        self.assertIn('copy_rgb565_180_internal_direct(fb, pixels,', sketch)
        self.assertLess(sketch.index('const uint32_t copy_elapsed'), sketch.index('  gfx->syncTile('))
        self.assertIn('display_benchmark.active || fw_update_active || status.update_active', sketch)
        lock_start = sketch.index('  const bool ui_diagnostic =')
        lock_end = sketch.index('  if (!ui_lock)', lock_start)
        self.assertIn('!strncmp(command, "rgbcopy ", 8)', sketch[lock_start:lock_end])
        self.assertIn('  rgb_trial_copy_us = 0;', sketch)
        self.assertIn('  rgb_trial_copy_report();', sketch)
        for name in baseline:
            if name not in ('DisplayRgbRenderTrial.ino', 'render-trial-manifest.json'):
                self.assertEqual(baseline[name], trial[name], name)
        helper = trial['src/RgbTrialTileCopy.h'].decode()
        self.assertNotIn('malloc', helper)
        self.assertNotIn('new ', helper)
        self.assertIn('std::memcpy', helper)

    def test_pipeline_trial_guards_all_writers_and_drains_measurement_window(self):
        trial = TRIAL.generated_files(pipeline=True)
        sketch = trial['DisplayRgbRenderTrial.ino'].decode()
        self.assertIn('#define OFE_MODULE_FW_PATCH 76', sketch)
        self.assertIn('RC-PipelineTrial', sketch)
        self.assertIn('#define OFE_RGB_PIPELINED_SYNC 1', sketch)
        self.assertIn('static bool rgb_trial_bulk_copy = false;', sketch)
        start = sketch.index('class OfeEspLcdRgbDisplay :')
        end = sketch.index('static OfeEspLcdRgbDisplay* gfx', start)
        driver = sketch[start:end]
        self.assertEqual(driver.count('sync_.directDraw(framebuffer_);'), 4)
        self.assertEqual(driver.count('if (!framebuffer_) return;'), 5)
        self.assertIn('sync_.acquire(framebuffer_);\n    return framebuffer_;', driver)
        self.assertIn('bool syncDrain()', driver)
        start = sketch.index('static void display_benchmark_start_event(lv_event_t*) {')
        end = sketch.index('static void display_benchmark_back_event', start)
        self.assertLess(sketch[start:end].index('syncDrain()'), sketch[start:end].index('const uint32_t now'))
        start = sketch.index('static void display_benchmark_finish(uint32_t now) {')
        end = sketch.index('static void display_benchmark_start_event', start)
        self.assertLess(sketch[start:end].index('syncDrain()'), sketch[start:end].index('now = millis();'))
        self.assertIn('!strncmp(command, "rgbpipeline ", 12)', sketch)
        self.assertIn('gfx->setPipelined(!strcmp(argument, "overlap"))', sketch)
        self.assertEqual(TRIAL.generated_files(copy_trial=True)['build_opt.h'], trial['build_opt.h'])


if __name__ == '__main__':
    unittest.main()
