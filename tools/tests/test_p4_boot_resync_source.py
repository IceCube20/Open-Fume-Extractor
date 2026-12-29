"""Isolate the P4 boot-resync comparison from rendering and live orientation."""
from pathlib import Path
import re
import unittest

from tools.tests.display_ui_invariants import function

ROOT = Path(__file__).resolve().parents[2]
P4 = ROOT / "Module/DisplayModule_P4_800x480"


class P4BootResyncTests(unittest.TestCase):
    def test_native_boot_keeps_guards_without_forced_dma_restart(self):
        source = (P4/(P4.name+".ino")).read_text(encoding="utf-8-sig")
        setup = source.split("void setup() {", 1)[1].split("void loop() {", 1)[0]
        boot = setup[setup.rindex("  if (render_native()) {"):setup.index("  RS485.begin(")]
        self.assertIn('if (!lvgl_ready || !native_presented) native_render_fail(', boot)
        self.assertIn('if (render_triple() && !render_sync_drain()) native_render_fail(', boot)
        self.assertIn('if (!render_store(render_mode)) native_render_fail(', boot)
        self.assertIn('native_boot_confirmed = true;', boot)
        self.assertIn('delay(40);', boot)
        self.assertIn('boot DMA resync skipped', boot)
        self.assertNotIn('requestDmaResync(', setup)
        self.assertNotIn('esp_lcd_rgb_panel_restart(', setup)
        self.assertLess(boot.index('render_sync_drain()'), boot.index('render_store(render_mode)'))
        self.assertLess(boot.index('render_store(render_mode)'), boot.index('native_boot_confirmed = true'))
        patch = re.search(r'^#define OFE_MODULE_FW_PATCH (\d+)$', source, re.M)
        self.assertIsNotNone(patch)
        self.assertGreaterEqual(int(patch.group(1)), 48)

    def test_fast_profile_and_manual_comparison_are_retained(self):
        source = (P4/(P4.name+".ino")).read_text(encoding="utf-8-sig")
        profile = (P4/"OfeP4RenderExperiment.h").read_text()
        board = (P4/"OfeP4Board.h").read_text()
        panel = (P4/"src/OfeP4RgbDisplay.h").read_text()
        sync = (P4/"src/OfeRgbFrameSync.h").read_text()
        self.assertIn('constexpr uint8_t defaultMode = 4;', profile)
        self.assertIn('return mode == 2 || mode == 4;', profile)
        self.assertIn('return mode == 4 || mode == 5;', profile)
        self.assertIn('#define DISPLAY_RGB_PCLK_HZ 24000000', board)
        self.assertIn('#define DISPLAY_RGB_BOUNCE_BUFFER_LINES 20', board)
        self.assertIn('triple_requested_ ? 3 : 2', panel)
        self.assertIn('gfx->presentNative(px_map)', function(source, 'lvgl_flush_cb'))
        self.assertIn('lv_display_set_3rd_draw_buffer', function(source, 'lvgl_init_ui'))
        self.assertIn('callbacks.on_frame_buf_complete = ofe_rgb_frame_complete', sync)
        self.assertIn('apply_pending_display_rotation();', function(source, 'process_display_ui_once'))
        # Explicit rgbresync remains available solely for controlled A/B tests.
        self.assertIn('rgb_resync_pending.store(true', function(source, 'serial_cli_execute'))


if __name__ == "__main__":
    unittest.main()
