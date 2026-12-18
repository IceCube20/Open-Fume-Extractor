from pathlib import Path
import runpy
import unittest

ROOT = Path(__file__).resolve().parents[2]
PROMOTION = runpy.run_path(str(ROOT / 'tools/boards/rgb_rendering_promotion.py'))


class ProductionRgbTests(unittest.TestCase):
    def test_confirmed_renderer_is_enabled_without_trial_instrumentation(self):
        for folder, version in (('DisplayModule_800x480', 88), ('DisplayModule_P4_800x480', 48)):
            path = ROOT / 'Module' / folder
            source = (path / (folder + '.ino')).read_text(encoding='utf-8')
            self.assertIn('#define OFE_MODULE_FW_PATCH ' + str(version), source)
            self.assertIn('#define OFE_MODULE_FW_SUFFIX "RC"', source)
            self.assertIn('#define OFE_RGB_FONT_CACHE 1', source)
            self.assertIn('#define OFE_RGB_PIPELINED_SYNC 1', source)
            for token in ('RgbTrial', 'rgb_trial_', 'ppafill', 'rgbtiming', 'rgbpipeline', 'rgbcopy',
                          'P4 TIME', 'P4 FILL EVAL', 'rgb_trial_copy_report'):
                self.assertNotIn(token, source)
            self.assertIn('-DOFE_RGB_RENDER_DIAGNOSTICS=0', (path / 'build_opt.h').read_text())
            for name, expected in PROMOTION['stable_headers']().items():
                if name != 'OfeRgbFrameSync.h':
                    self.assertEqual((path / 'src' / name).read_text(), expected)
            sync = (path / 'src/OfeRgbFrameSync.h').read_text()
            self.assertNotIn('micros()', sync)
            self.assertNotIn('report()', sync)
            self.assertIn('if (!back || !front_) return false;', sync)
            self.assertIn('back = nullptr;', sync)
            self.assertIn('callbacks.on_frame_buf_complete = ofe_rgb_frame_complete', sync)
            self.assertIn('queued_epoch_ = before', sync)
            self.assertIn('pdMS_TO_TICKS(150)', sync)
            self.assertIn('bool copyReleased = true', sync)
            self.assertIn('if (copyReleased) repair(back);', sync)
            self.assertIn('uint16_t* frontBuffer() const', sync)
        s3 = ROOT / 'Module/DisplayModule_800x480/src/OfeRgbFrameSync.h'
        p4 = ROOT / 'Module/DisplayModule_P4_800x480/src/OfeRgbFrameSync.h'
        self.assertEqual(s3.read_text(), p4.read_text())

    def test_board_specific_settings_and_copy_paths(self):
        s3 = ROOT / 'Module/DisplayModule_800x480'
        p4 = ROOT / 'Module/DisplayModule_P4_800x480'
        s3_source = (s3 / (s3.name + '.ino')).read_text(encoding='utf-8')
        s3_flags = (s3 / 'build_opt.h').read_text()
        for flag in ('-DDISPLAY_ROTATION=2', '-DDISPLAY_RGB_PCLK_HZ=16000000',
                     '-DLVGL_DRAW_BUFFER_LINES_FAST=40', '-DDISPLAY_RGB_BOUNCE_BUFFER_LINES=10'):
            self.assertIn(flag, s3_flags)
        self.assertIn('copy_rgb565_180_internal_direct(fb, pixels,', s3_source)
        self.assertIn('get_frame_buffer(panel_, 2, &fb0, &fb1, static_cast<void**>(nullptr))', s3_source)
        self.assertIn('get_frame_buffer(panel_, 3, &fb0, &fb1, &fb2, static_cast<void**>(nullptr))', s3_source)
        p4_source = (p4 / (p4.name + '.ino')).read_text(encoding='utf-8')
        for token in ('#define LVGL_DRAW_BUFFER_LINES_FAST 60', 'next_ms == 0 ? 1U :',
                      'copy_rgb565_180_internal_direct(fb, pixels,', 'p4_fill_selector.install()',
                      'gfx->presentNative(px_map)', 'lv_display_set_3rd_draw_buffer'):
            self.assertIn(token, p4_source)
        panel = (p4 / 'src/OfeP4RgbDisplay.h').read_text()
        for token in ('.num_fbs = static_cast<uint8_t>(triple_requested_ ? 3 : 2)', 'sync_.acquire(framebuffer_)', 'sync_.directDraw(framebuffer_)',
                      'src_stride == DISPLAY_RGB_WIDTH', 'ofe_p4::rgb_pins'):
            self.assertIn(token, panel)
        selector = (p4 / 'src/OfeP4FillSelector.h').read_text()
        self.assertIn('(static_cast<uint64_t>(minimum) - 1U) / height', selector)
        policy = (p4 / 'src/OfeP4PpaPolicy.h').read_text()
        self.assertIn('referenceMinimum = 65537', policy)
        self.assertIn('ofe_p4_ppa_policy::defaults(OFE_P4_PPA_IMG)', selector)
        self.assertNotIn('micros', selector)
        self.assertNotIn('Statistics', selector)
        self.assertNotIn('select(uint32_t', selector)


if __name__ == '__main__':
    unittest.main()
