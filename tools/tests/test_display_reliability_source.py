"""Integration/lifetime guards supplement executable production fault injection."""
from pathlib import Path
import unittest

from tools.tests.display_ui_invariants import function

ROOT = Path(__file__).resolve().parents[2]
NAMES = ('DisplayModule_320x480', 'DisplayModule_ST7796_320x480',
         'DisplayModule_800x480', 'DisplayModule_P4_800x480')


class DisplayReliabilityTests(unittest.TestCase):
    def test_required_caches_stop_setup_and_arduino_loop(self):
        for name in NAMES:
            with self.subTest(display=name):
                source = (ROOT/'Module'/name/(name+'.ino')).read_text(encoding='utf-8-sig')
                init = function(source, 'init_psram_caches')
                self.assertTrue(init.startswith('static bool '))
                required = ['selected_module_psram', 'detail_parse_scratch_psram', 'universal_module_cache']
                if '800x480' in name:
                    required += ['last_drawn_status_psram']
                self.assertIn('if (!status_exchange.begin(status_model, status_gui)) return false;', init)
                self.assertLess(init.index('status_exchange.begin('), init.index('  return '))
                result = init[init.rindex('  return '):]
                for pointer in required:
                    self.assertIn(pointer, result)
                self.assertNotIn('fw_update_write_buffer', result)
                setup = source.split('void setup() {', 1)[1].split('void loop() {', 1)[0]
                self.assertIn('display_caches_ready = init_psram_caches();', setup)
                error = setup.index('  if (!display_caches_ready) {')
                end = setup.index('\n  }', error) + 4
                branch = setup[error:end]
                self.assertIn('BOOT ERROR:', branch)
                self.assertIn('gfx->print(', branch)
                self.assertIn('backlight_on();', branch)
                self.assertTrue(branch.endswith('    return;\n  }'))
                self.assertNotIn('while (', branch)
                for consumer in ('lvgl_init_ui();', 'display_wifi.begin(', 'start_rs485_task_if_enabled();', 'display_gui.begin('):
                    self.assertLess(end, setup.index(consumer), consumer)
                loop = source.split('void loop() {', 1)[1]
                # RGB diagnostics deliberately remain accessible after a failed
                # cache allocation; bus/GUI consumers must still stop here.
                guard = ('if (!display_caches_ready) { serial_cli_tick(); delay(100); return; }'
                         if '800x480' in name else
                         'if (!display_caches_ready) { delay(100); return; }')
                for consumer in ('poll_rs485();', 'process_display_ui_once();'):
                    self.assertLess(loop.index(guard), loop.index(consumer))
                if '800x480' not in name:
                    self.assertLess(loop.index(guard), loop.index('serial_cli_tick();'))
                # No large emergency record is placed back on an automatic stack.
                self.assertNotRegex(source, r'\bDisplayModuleDetail\s+\w+\s*(?:[;={])')
                handler = function(source, 'handle_display_module_detail')
                self.assertLess(handler.index('!detail_parse_scratch_psram'), handler.index('detail_parse_scratch;'))
                legacy = function(source, 'parse_display_extension')
                self.assertLess(legacy.index('!detail_parse_scratch_psram'), legacy.index('detail_parse_scratch;'))

    def test_editor_cleanup_copies_and_order(self):
        headers = []
        hides = []
        for name in NAMES:
            folder = ROOT/'Module'/name
            source = (folder/(name+'.ino')).read_text(encoding='utf-8-sig')
            header = (folder/'src/OfeDisplayControlsUi.inc.h').read_bytes()
            headers.append(header)
            text = header.decode()
            self.assertLess(text.index('next_controls_signature) return;'), text.index('lv_numeric_hide();'))
            self.assertLess(text.index('source == ui_detail_controls'), text.index('lv_numeric_hide();'))
            self.assertLess(text.index('lv_numeric_hide();'), text.index('lv_obj_clean(ui_detail_controls);'))
            self.assertIn('source = lv_obj_get_parent(source)', text)
            hide = function(source, 'lv_numeric_hide')
            self.assertLess(hide.index('ui_numeric_source = nullptr;'), hide.index('lv_obj_delete(overlay)'))
            hides.append(hide)
        self.assertTrue(all(h == headers[0] for h in headers))
        self.assertTrue(all(h == hides[0] for h in hides))

    def test_rgb_rejects_before_ota_ownership_and_pointer_use(self):
        for name in NAMES[2:]:
            source = (ROOT/'Module'/name/(name+'.ino')).read_text(encoding='utf-8-sig')
            begin = function(source, 'handle_fw_begin')
            for mutation in ('fw_update_size =', 'fw_update_buffer_reset();', 'display_wifi.beginUpdate()', 'display_firmware_writer.begin('):
                self.assertLess(begin.index('!fw_update_write_buffer'), begin.index(mutation))
            for symbol in ('fw_update_buffer_append', 'fw_update_buffer_flush'):
                body = function(source, symbol)
                self.assertIn('{\n  if (!fw_update_write_buffer) return false;', body)


if __name__ == '__main__':
    unittest.main()
