"""Keep the experimental DIRECT sketch isolated and fail closed on source drift."""
import importlib.util
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location('rgb_direct_generator', ROOT / 'tools/benchmarks/prepare_rgb_direct_trial.py')
generator = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(generator)


class RgbDirectTrialTests(unittest.TestCase):
    def test_isolated_trial_keeps_production_and_transport_features(self):
        before = (generator.PRODUCTION / 'DisplayModule_800x480.ino').read_bytes()
        files = generator.generated_files()
        self.assertEqual(before, (generator.PRODUCTION / 'DisplayModule_800x480.ino').read_bytes())
        sketch = files['DisplayRgbDirectTrial.ino'].decode()
        self.assertIn('.num_fbs = 2,', sketch)
        self.assertIn('LV_DISPLAY_RENDER_MODE_DIRECT);', sketch)
        self.assertIn('lvgl_draw_buf = static_cast<uint8_t*>(rgb_direct_swap.buffer(1));', sketch)
        self.assertIn('"RC-DirectTrial"', sketch)
        self.assertIn('-DDISPLAY_ROTATION=0', files['build_opt.h'].decode())
        self.assertIn('-DDISPLAY_RGB_PCLK_HZ=16000000', files['build_opt.h'].decode())
        for unchanged in ('static bool poll_rs485', 'OfeDisplayGuiTask', 'OfeDisplayStatusExchange',
                          '.hsync_gpio_num = 39', '.vsync_gpio_num = 41', '.de_gpio_num = 40',
                          '.pclk_gpio_num = 42', 'DISPLAY_RS485_TASK_PRIORITY 1'):
            self.assertTrue(unchanged in sketch, unchanged)
        for name, data in files.items():
            if name.startswith('src/') and name != 'src/OfeRgbDirectSwap.h':
                self.assertEqual(data, (generator.PRODUCTION / name).read_bytes())
        self.assertFalse(any('privateconfig' in name.lower() for name in files))

    def test_no_sram_tile_or_copy_flush_and_no_flush_ready_on_failed_swap(self):
        sketch = generator.generated_files()['DisplayRgbDirectTrial.ino'].decode()
        begin = sketch.index('static void reserve_lvgl_draw_buffer_early(uint32_t screen_w) {')
        self.assertNotIn('allocateDraw', sketch[begin:sketch.index('static void prepare_large_lvgl_tiles(', begin)])
        begin = sketch.index('static void lvgl_flush_cb(lv_display_t* disp, const lv_area_t* area, uint8_t* px_map) {')
        flush = sketch[begin:sketch.index('\n}\n', begin)]
        self.assertIn('if (last)', flush)
        self.assertNotIn('draw16bitRGBBitmap', flush)
        self.assertLess(flush.index('ESP.restart();'), flush.index('lv_display_flush_ready(disp);'))
        self.assertIn('while (true) delay(1000);', flush)

    def test_stale_generator_anchor_does_not_silently_patch_wrong_code(self):
        with self.assertRaises(ValueError):
            generator.patch_source('not the expected production source')


if __name__ == '__main__':
    unittest.main()
