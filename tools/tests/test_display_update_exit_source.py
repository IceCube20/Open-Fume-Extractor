from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
NAMES = ("DisplayModule_320x480", "DisplayModule_800x480",
         "DisplayModule_ST7796_320x480", "DisplayModule_P4_800x480")


class DisplayUpdateExitTests(unittest.TestCase):
    def test_shared_policy_and_ui(self):
        for file in ("OfeDisplayUpdateExit.h", "OfeDisplayUpdateExitUi.inc.h"):
            copies = [(ROOT / "Module" / name / "src" / file).read_bytes() for name in NAMES]
            self.assertTrue(all(data == copies[0] for data in copies))

    def test_abort_and_gui_ownership(self):
        for name in NAMES:
            with self.subTest(display=name):
                source = (ROOT / "Module" / name / (name + ".ino")).read_text(encoding="utf-8-sig")
                abort = source.split("static void fw_update_abort_local() {", 1)[1].split("\n}", 1)[0]
                self.assertNotIn("display_update_exit.requestAbort()", abort)
                timeout = source.split("static void fw_update_check_timeout() {", 1)[1].split("\n}", 1)[0]
                self.assertLess(timeout.index("fw_update_abort_local();"), timeout.index("display_update_exit.requestAbort();"))
                command = source.split("    case CMD_FW_ABORT:\n      if (fw_update_reboot_ms.load())", 1)[1].split("    case CMD_FW_REBOOT:", 1)[0]
                self.assertLess(command.index("send_status_response(req, STATUS_OK)"), command.index("display_update_exit.requestAbort()"))
                self.assertNotIn("lv_", abort)
                self.assertNotIn('show_status_message(update_message_text("Update aborted"));', source)
                gui = source.split("static void process_display_ui_once() {", 1)[1].split("void setup()", 1)[0]
                self.assertLess(gui.index("apply_deferred_ui_updates();"), gui.index("update_exit_tick();"))
                self.assertNotIn("update_exit_tick();", source.split("void loop() {", 1)[1])
                status = source.split("static void lv_create_status_screen() {", 1)[1].split("\n}", 1)[0]
                self.assertIn("LV_SYMBOL_LEFT, lv_update_abort_back_event", status)
                self.assertIn("LV_ALIGN_BOTTOM_LEFT, 12, -12", status)
                self.assertIn("LV_OBJ_FLAG_HIDDEN", status)
                self.assertIn("  ui_status_back = nullptr;", source)

    def test_update_screen_closes_connection_overlay_before_rendering(self):
        for name in NAMES:
            with self.subTest(display=name):
                folder = ROOT / "Module" / name
                source = (folder / (name + ".ino")).read_text(encoding="utf-8-sig")
                show = source.split("static void show_update_screen(", 1)[1].split("\n}\n", 1)[0]
                ready = show.index("if (!lvgl_ready) return;")
                close = show.index("if (OfeDisplayWifiUi::isOpen()) OfeDisplayWifiUi::closePanel();")
                self.assertLess(ready, close)
                self.assertLess(close, show.index("lv_set_text(ui_update_target, target_text);"))
                self.assertLess(close, show.index("lv_screen_switch(ui_update_screen);"))
                progress = source.split("static void draw_update_progress_throttled(", 1)[1].split("\n}\n", 1)[0]
                self.assertLess(progress.index("if (ui_needs_defer())"), progress.index("show_update_screen("))
                self.assertLess(progress.index("show_update_screen("), progress.index("fw_update_render_screen_now("))

    def test_connection_overlay_cannot_reopen_during_local_update(self):
        copies = []
        for name in NAMES:
            with self.subTest(display=name):
                path = ROOT / "Module" / name / "src/OfeDisplayWifiUi.inc.h"
                copies.append(path.read_bytes())
                ui = path.read_text(encoding="utf-8-sig")
                opener = ui.split("  void open() {", 1)[1].split("  void close() {", 1)[0]
                self.assertLess(opener.index("if (root_ || fw_update_active.load() || fw_update_reboot_ms.load()) return;"),
                                opener.index("root_=lv_obj_create(lv_layer_top());"))
                closer = ui.split("  void close() {", 1)[1].split("  void refresh() {", 1)[0]
                self.assertIn("lv_timer_delete(timer_); timer_=nullptr;", closer)
                self.assertIn("lv_obj_delete(root_); root_=nullptr;", closer)
                self.assertNotIn("display_wifi.save", closer)
        self.assertTrue(all(data == copies[0] for data in copies))

    def test_local_update_retains_its_actual_transfer_route(self):
        for name in NAMES:
            with self.subTest(display=name):
                source = (ROOT/"Module"/name/(name+".ino")).read_text(encoding="utf-8-sig")
                self.assertIn("static std::atomic<bool> fw_update_wireless{false};", source)
                begin = source.split("static void handle_fw_begin(const Frame& req) {", 1)[1].split("\n}\n", 1)[0]
                self.assertLess(begin.index("if (fw_update_active)"), begin.index("fw_update_wireless.store(display_wifi.wireless());"))
                self.assertLess(begin.index("fw_update_wireless.store(display_wifi.wireless());"),
                                begin.index('draw_update_progress_throttled(module_addr, 0, "Preparing display firmware", true);'))
                capture = begin.index("fw_update_wireless.store(display_wifi.updateWireless());")
                self.assertLess(begin.index("if (!display_wifi.beginUpdate())"), capture)
                writer = "display_firmware_writer" if "800x480" in name else "Update"
                self.assertLess(capture, begin.index("if (!"+writer+".begin("))
                show = source.split("static void show_update_screen(", 1)[1].split("\n}\n", 1)[0]
                self.assertIn("const char* transfer_text = fw_update_wireless.load()", show)
                self.assertIn('tr("Receiving firmware over WiFi", "Firmware per WLAN")', show)
                self.assertIn('tr("Receiving firmware over RS485", "Firmware per RS485")', show)
                self.assertIn('local_update ? transfer_text : tr("External module update", "Externes Modul-Update")', show)
                self.assertNotIn("display_wifi.updateWireless()", show)
                self.assertNotIn("display_wifi.view()", show)
                for function in ("fw_update_abort_local()", "handle_fw_end(const Frame& req)"):
                    body = source.split("static void "+function+" {", 1)[1].split("\n}\n", 1)[0]
                    self.assertNotIn("fw_update_wireless.store", body)
                self.assertNotIn('tr("RS485 firmware transfer", "RS485-Firmware wird empfangen")', source)


if __name__ == "__main__":
    unittest.main()
