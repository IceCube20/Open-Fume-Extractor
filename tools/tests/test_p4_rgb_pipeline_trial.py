from pathlib import Path
import unittest

from tools.benchmarks import prepare_p4_rgb_pipeline_trial as trial


class P4RgbPipelineTests(unittest.TestCase):
    def test_isolated_port_retains_p4_board_and_transport(self):
        source = trial.PRODUCTION / 'DisplayModule_P4_800x480.ino'
        original = source.read_bytes()
        files = trial.generated_files()
        self.assertEqual(source.read_bytes(), original)
        for name in ('OfeP4Board.h', 'src/OfeDisplayWifi.h', 'src/OfeP4DisplayBle.h',
                     'src/OfeP4FirmwareGuard.h', 'src/OfeP4PpaConfig.h', 'ofe_lv_conf.h',
                     'src/OfeDisplayGuiTask.h', 'src/OfeDisplayMemory.h'):
            self.assertEqual(files[name], (trial.PRODUCTION / name).read_bytes(), name)
        board = files['OfeP4Board.h'].decode()
        for text in ('#define DISPLAY_ROTATION 0', '#define DISPLAY_RGB_PCLK_HZ 24000000',
                     '#define DISPLAY_RGB_BOUNCE_BUFFER_LINES 20'):
            self.assertIn(text, board)
        self.assertFalse(any('privateconfig' in name.lower() for name in files))
        self.assertEqual(files['SproutIcon.h'],
                         (trial.PRODUCTION.parent / 'DisplayModule_320x480/SproutIcon.h').read_bytes())

    def test_double_buffer_ownership_and_both_orientations(self):
        files = trial.generated_files()
        driver = files['src/OfeP4RgbDisplay.h'].decode()
        sketch = files['DisplayP4PipelineTrial.ino'].decode()
        for text in ('.num_fbs = 2,', 'sync_.attach(panel_)',
                     'get_frame_buffer(panel_, 2, &fb0, &fb1)', 'sync_.begin(fb0)',
                     'sync_.acquire(framebuffer_);', 'bool syncDrain()', 'sync_.present(panel_, framebuffer_)'):
            self.assertIn(text, driver)
        self.assertEqual(driver.count('sync_.directDraw(framebuffer_);'), 4)
        self.assertIn('if (!framebuffer_) return;', driver)
        self.assertIn('.vsync_back_porch = 16', driver)
        self.assertIn('ofe_p4::rgb_pins', driver)
        for text in ('#define OFE_RGB_FONT_CACHE 1', '#define OFE_RGB_DEFERRED_SYNC 1',
                     '#define OFE_RGB_SCHEDULED_SYNC 1', '#define OFE_RGB_PIPELINED_SYNC 1',
                     'ofe_rgb_trial::copy0Direct', 'gfx->syncTile(area->x1, area->y1,',
                     'copy_rgb565_180_internal_direct', 'gfx->syncTile(DISPLAY_RGB_WIDTH - area->x2 - 1,',
                     'target=DISPLAY_P4_800X480;', '#define OFE_MODULE_FW_PATCH 31',
                     '#define OFE_MODULE_FW_SUFFIX "RC-PipelineTrial"', 'ESP_IDF_VERSION_VAL(5, 5, 5)',
                     'DISPLAY BENCHMARK INVALID:', 'gfx->syncDrain()', 'gfx->syncResetStatistics()',
                     '#define OFE_RGB_SYNC_PRINTF debug_printf'):
            self.assertIn(text, sketch)
        self.assertNotIn('OfeEspLcdRgbDisplay', sketch)
        self.assertIn('-DOFE_RGB_RENDER_DIAGNOSTICS=0', files['build_opt.h'].decode())
        self.assertNotIn('-DDISPLAY_ROTATION=2', files['build_opt.h'].decode())
        self.assertIn('p4_print_renderer_stats();', sketch)
        self.assertIn('if (strcmp(argument, "direct"))', sketch)
        self.assertNotIn('Usage: rgbcopy [bulk|direct]', sketch)
        self.assertIn('#define LVGL_DRAW_BUFFER_LINES_FAST 60', sketch)
        self.assertIn('#define DISPLAY_LVGL_HANDLER_INTERVAL_MS 2', sketch)
        self.assertIn('lvgl_handler_wait_ms = next_ms == 0 ? 1U :', sketch)
        self.assertIn('if (i && lines_try[i] >= LVGL_DRAW_BUFFER_LINES_FAST) continue;', sketch)
        self.assertIn('if (i && draw_buf_lines_try[i] >= LVGL_DRAW_BUFFER_LINES_FAST) continue;', sketch)
        self.assertIn('-DOFE_RGB_WIDGET_POOL_PSRAM=1', files['build_opt.h'].decode())
        self.assertIn('Renderer=ppaimage', trial.FQBN)
        self.assertIn('src_stride == DISPLAY_RGB_WIDTH', driver)

    def test_shared_handoff_not_a_p4_fork(self):
        files = trial.generated_files()
        for name in ('RgbTrialDirtyRows.h', 'RgbTrialDeferredRows.h', 'RgbTrialPageFlip.h'):
            self.assertEqual(files['src/' + name], (Path(trial.__file__).parent / name).read_bytes())
        with self.assertRaisesRegex(ValueError, 'anchor changed'):
            trial.patch_source('not our sketch', 'not our driver')

    def test_fill_trial_is_opt_in_and_retains_all_working_handoff_code(self):
        original = trial.generated_files()
        files = trial.generated_files(fill_trial=True)
        for name in ('src/OfeP4RgbDisplay.h', 'src/RgbTrialPageFlip.h', 'ofe_lv_conf.h',
                     'OfeP4Board.h', 'src/OfeP4Ppa.cpp', 'build_opt.h'):
            self.assertEqual(files[name], original[name])
        self.assertNotIn('src/P4PpaFillTrial.h', original)
        sketch = files['DisplayP4PpaFillTrial.ino'].decode()
        for marker in ('#define OFE_MODULE_FW_PATCH 32', 'RC-PpaFillTrial',
                       'p4_fill_selector.install()', 'p4_fill_selector.reset()',
                       'P4 FILL EVAL:', 'Selector::parse(argument, pixels)',
                       '!strncmp(command, "ppafill ", 8)',
                       'finish benchmark/update before changing selection',
                       'if (!gfx->syncDrain() || !p4_fill_selector.select(pixels))'):
            self.assertIn(marker, sketch)
        diagnostic = sketch[sketch.index('  const bool ui_diagnostic ='):]
        self.assertLess(diagnostic.index('!strcmp(command, "ppafill")'),
                        diagnostic.index('OfeDisplayGuiTask::DiagnosticLock ui_lock'))
        self.assertIn('  lv_init();\n  debug_printf("P4 PPA FILL selector:', sketch)
        self.assertNotEqual(trial.trial_paths(True)[0], trial.TRIAL)
        self.assertNotEqual(trial.trial_paths(True)[2], trial.DELIVERY)

    def test_timing_trial_retains_handoff_and_preserves_rollback(self):
        original = trial.generated_files(fill_trial=True)
        files = trial.generated_files(timing_trial=True)
        for name in ('src/OfeP4RgbDisplay.h', 'src/RgbTrialPageFlip.h', 'ofe_lv_conf.h',
                     'OfeP4Board.h', 'build_opt.h', 'src/P4PpaFillTrial.h'):
            self.assertEqual(files[name], original[name])
        source = files['DisplayP4TimingTrial.ino'].decode()
        for marker in ('#define OFE_MODULE_FW_PATCH 33', 'RC-TimingTrial',
                       'if (p4_fill_ready) p4_fill_selector.select(65536)',
                       'default CPU <=65536 pixels', 'p4_timing_pending = true',
                       'ofe_p4_timing::Kind::Handler', 'ofe_p4_timing::Kind::Flush',
                       'ofe_p4_timing::begin(p4_timing_enabled)',
                       'static void display_benchmark_finish(uint32_t now) {\n  ofe_p4_timing::recorder().stop();',
                       'outside-handler-calls=', 'exclusive=%.3f ms/frame',
                       'if (!display_benchmark.active && ofe_p4_timing::recorder().active())',
                       'P4 TIME: no completed frames; times not normalized',
                       'ui_benchmark_result = nullptr;\n  display_benchmark.active = false;\n  ofe_p4_timing::recorder().clear();',
                       'finish benchmark/update before changing selection'):
            self.assertIn(marker, source)
        diagnostic = source[source.index('  const bool ui_diagnostic ='):]
        self.assertLess(diagnostic.index('!strcmp(command, "rgbtiming")'),
                        diagnostic.index('OfeDisplayGuiTask::DiagnosticLock ui_lock'))
        tick = source[source.index('static void display_benchmark_tick() {'):]
        self.assertLess(tick.index('if (p4_timing_pending)'), tick.index('display_benchmark.started_ms = started'))
        self.assertLess(tick.index('display_benchmark_reset_counters(started)'),
                        tick.index('ofe_p4_timing::begin(p4_timing_enabled)'))
        self.assertLess(source.index('static uint32_t perf_frames = 0;'),
                        source.index('static void p4_timing_report() {'))
        for operation, kind in (('fill', 'PpaFill'), ('blend', 'PpaBlend')):
            ppa = files['src/OfeP4Ppa.cpp'].decode()
            self.assertIn('ofe_p4_timing::Kind::' + kind, ppa)
            self.assertIn('__real_ppa_do_' + operation + '(client, config)', ppa)
        self.assertNotEqual(trial.trial_paths(timing_trial=True)[2], trial.trial_paths(fill_trial=True)[2])
        self.assertEqual(len(trial.TIMED_DRAWS), 12)


if __name__ == '__main__':
    unittest.main()
