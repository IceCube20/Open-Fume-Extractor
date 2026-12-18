from pathlib import Path
import unittest

from tools.tests.display_ui_invariants import function

ROOT = Path(__file__).resolve().parents[2]
P4 = ROOT/"Module/DisplayModule_P4_800x480"


class P4RotationSourceTests(unittest.TestCase):
    def setUp(self):
        self.source = (P4/(P4.name+".ino")).read_text(encoding="utf-8-sig")

    def test_candidate_only_replaces_native_180_degree_cpu_work(self):
        flush = function(self.source, "lvgl_flush_cb")
        native, partial = flush.split("// Mode 0 retains", 1)
        rotation = native.split("if (render_rotation() == 2) {", 1)[1]
        self.assertIn("if (p4_rotation_fast)", rotation)
        self.assertIn("ofe_p4_rotation::blocked(", rotation)
        self.assertIn("else\n          rotate_rgb565_180_inplace(", rotation)
        self.assertLess(native.index("if (!render_direct())"), native.index("ofe_p4_rotation::blocked("))
        self.assertLess(native.index("ofe_p4_rotation::blocked("), native.index("gfx->presentNative(px_map)"))
        self.assertNotIn("ofe_p4_rotation::", partial)
        self.assertIn("static bool p4_rotation_fast = false;", self.source)
        for board in ("DisplayModule_320x480", "DisplayModule_ST7796_320x480", "DisplayModule_800x480"):
            source = (ROOT/"Module"/board/(board+".ino")).read_text(encoding="utf-8-sig")
            self.assertNotIn("OfeP4Rotation.h", source)

    def test_workspace_is_bounded_internal_and_gui_owned(self):
        header = (P4/"src/OfeP4Rotation.h").read_text()
        self.assertIn("constexpr size_t blockBytes = 512;", header)
        self.assertIn("scratch[2][blockWords] OFE_P4_ROTATION_DRAM", header)
        self.assertIn("OFE_P4_ROTATION_DRAM DRAM_ATTR", header)
        for forbidden in ("malloc(", "new ", "heap_caps_", "vTaskDelay", "delay(", "ESP.restart", "esp_cache_msync"):
            self.assertNotIn(forbidden, header)
        self.assertLess(header.index("memcpy(scratch[1]"), header.index("memcpy(pixels + lo"))
        self.assertIn("remaining >= 2U * blockPixels", header)
        cli = function(self.source, "serial_cli_execute")
        self.assertIn("|| rotation_command ||", cli)
        self.assertLess(cli.index("DiagnosticLock ui_lock"), cli.index("serial_cli_rotation_copy(command + 7)"))
        setter = function(self.source, "serial_cli_rotation_copy")
        self.assertIn("display_benchmark.active || fw_update_active", setter)
        self.assertIn("status.update_active", setter)
        self.assertLess(setter.index("display_benchmark.active"), setter.index("p4_rotation_fast = requested"))
        self.assertNotIn("render_store", setter)
        self.assertNotIn("request_display_rotation", setter)

    def test_saved_benchmark_labels_use_captured_orientation_and_backend(self):
        self.assertIn("p4_last_benchmark.rotation_degrees = uint8_t(render_rotation() * 90U);", self.source)
        self.assertIn("p4_last_benchmark.rotation_fast = p4_rotation_fast;", self.source)
        printer = function(self.source, "p4_print_benchmark_sync")
        self.assertIn("P4 BENCH ROTATE:", printer)
        self.assertIn("b.rotation_degrees", printer)
        self.assertIn("b.rotation_fast", printer)
        self.assertNotIn("render_rotation()", printer)
        self.assertNotIn("p4_rotation_fast", printer)
        setup = self.source.split("void setup() {", 1)[1].split("void loop() {", 1)[0]
        self.assertNotIn("requestDmaResync(", setup)
        self.assertIn("boot DMA resync skipped", setup)


if __name__ == "__main__":
    unittest.main()
