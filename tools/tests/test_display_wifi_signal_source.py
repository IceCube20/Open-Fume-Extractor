import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BOARDS = ("DisplayModule_320x480", "DisplayModule_ST7796_320x480",
          "DisplayModule_800x480", "DisplayModule_P4_800x480")


class WifiSignalTests(unittest.TestCase):
    def test_identical_fixed_size_fonts_and_signal_models(self):
        for header in ("OfeDisplayWifiSignal.h", "OfeDisplayWifiSignalFont.h", "OfeSerialPortFont.h"):
            copies = [(ROOT/"Module"/board/"src"/header).read_bytes() for board in BOARDS]
            self.assertTrue(all(item == copies[0] for item in copies))
        font = (ROOT/"Module"/BOARDS[0]/"src/OfeDisplayWifiSignalFont.h").read_text()
        bitmap = font.split("bitmap[] = {", 1)[1].split("};", 1)[0]
        data = bytes(int(n, 16) for n in re.findall(r"0x([0-9a-f]{2})", bitmap))
        self.assertEqual(len(data), 4 * 117)
        for before, after in zip(range(3), range(1, 4)):
            self.assertTrue(all(a & b == a for a, b in zip(data[before*117:(before+1)*117],
                                                          data[after*117:(after+1)*117])))
        self.assertEqual(font.count(".adv_w=280, .box_w=18, .box_h=13, .ofs_x=0, .ofs_y=-1"), 4)
        self.assertIn(".bpp=4", font)
        self.assertIn('"\\xEE\\x80\\x84", LV_SYMBOL_WIFI', font)
        # Compare with the exact original symbol, including antialiasing.
        original = Path.home()/"Documents/Arduino/libraries/lvgl/src/font/lv_font_montserrat_14.c"
        if original.is_file():
            raw = original.read_text(encoding="utf-8")
            glyph = raw.split('/* U+F1EB ', 1)[1].split('*/', 1)[1].split('/* U+', 1)[0]
            expected = bytes(int(n, 16) for n in re.findall(r"0x([0-9a-f]{2})", glyph))
            self.assertEqual(data[3*117:], expected)
        self.assertEqual(data[:117], data[117:234])  # Same point while disconnected/weak.

    def test_worker_snapshot_and_gui_throttle(self):
        for board in BOARDS:
            folder = ROOT/"Module"/board
            source = (folder/(board+".ino")).read_text(encoding="utf-8-sig")
            service = source.split("static bool lv_update_master_link_ui(", 1)[1].split(
                "static void lv_update_clock_ui()", 1)[0]
            self.assertIn(">= 1000UL", service)
            self.assertIn("const auto signal = display_wifi.signal();", service)
            self.assertIn("&& !signal_changed", service)
            self.assertNotIn("WiFi.RSSI", service)
            self.assertNotIn("display_wifi.view()", service)
            wifi = (folder/"src/OfeDisplayWifi.h").read_text()
            getter = wifi.split("Signal signal() {", 1)[1].split("  View view()", 1)[0]
            self.assertIn("portENTER_CRITICAL", getter)
            self.assertIn("shared_.wifi, shared_.rssi", getter)
            self.assertIn("portEXIT_CRITICAL", getter)
            self.assertNotIn("WiFi.", getter)

    def test_inactive_arcs_are_theme_aware_and_do_not_intercept_touch(self):
        for board in BOARDS:
            source = (ROOT/"Module"/board/(board+".ino")).read_text(encoding="utf-8-sig")
            header = source.split("static void lv_add_header(", 1)[1].split(
                "static void lv_screen_switch(", 1)[0]
            service = source.split("static bool lv_update_master_link_ui(", 1)[1].split(
                "static void lv_update_clock_ui()", 1)[0]
            self.assertIn("static lv_obj_t* ui_header_wifi_backdrops[10] = {nullptr};", source)
            self.assertLess(header.index("lv_obj_t* wifi_bg ="), header.index("lv_obj_t* link_lbl ="))
            self.assertIn("lv_obj_t* wifi_bg = lv_label(header, LV_SYMBOL_WIFI,", header)
            self.assertIn("ui_theme_color(0x667888, 0x7A8794)", header)
            self.assertIn("ui_theme_color(0x667888, 0x7A8794)", service)
            self.assertIn("lv_obj_set_size(wifi_bg, 24, 20);", header)
            self.assertIn("ofe_serial_port::center_icon(wifi_bg, true);", header)
            self.assertIn("lv_obj_remove_flag(wifi_bg, LV_OBJ_FLAG_CLICKABLE);", header)
            self.assertIn("lv_obj_add_flag(link_lbl, LV_OBJ_FLAG_CLICKABLE);", header)
            self.assertIn("ui_header_wifi_backdrops[ui_header_link_count] = wifi_bg;", header)
            self.assertIn("ui_header_wifi_backdrops[i] = nullptr;", source)
            self.assertIn("if (wifi && ui_header_wifi_signal.level() < 3)", service)
            self.assertIn("lv_obj_remove_flag(ui_header_wifi_backdrops[i], LV_OBJ_FLAG_HIDDEN);", service)
            self.assertIn("lv_obj_add_flag(ui_header_wifi_backdrops[i], LV_OBJ_FLAG_HIDDEN);", service)
            self.assertNotIn("lv_label_create", service)
            self.assertNotIn("lv_label(header", service)

    def test_raster_recovery_is_explicit_and_gui_owned(self):
        folder = ROOT/"Module/DisplayModule_P4_800x480"
        source = (folder/(folder.name+".ino")).read_text(encoding="utf-8-sig")
        cli = source.split("static void serial_cli_execute(", 1)[1].split("static void serial_cli_feed", 1)[0]
        self.assertIn('!strcmp(command, "rgbresync")', cli)
        self.assertIn("rgb_resync_pending.store(true", cli)
        self.assertNotIn("requestDmaResync", cli)
        self.assertNotIn("apply_pending_rgb_resync", cli)
        service = source.split("static void process_display_ui_once() {", 1)[1].split("void setup()", 1)[0]
        self.assertIn("apply_pending_rgb_resync();", service)
        helper = (folder/"src/OfeP4RgbResync.inc.h").read_text()
        self.assertNotIn("ESP.restart", helper)
        self.assertNotIn("setRotation", helper)
        self.assertNotIn("putU", helper)


if __name__ == "__main__":
    unittest.main()
