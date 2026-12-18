from pathlib import Path
import unittest

from tools.tests.display_ui_invariants import function


ROOT = Path(__file__).resolve().parents[2]
NAMES = ('DisplayModule_320x480', 'DisplayModule_800x480',
         'DisplayModule_ST7796_320x480', 'DisplayModule_P4_800x480')


class DisplayModuleCardTests(unittest.TestCase):
    def test_home_main_output_precedes_other_addressed_cards(self):
        copies = [(ROOT/'Module'/name/'src/OfeDisplayBridgeHomeUi.inc.h').read_bytes() for name in NAMES]
        self.assertTrue(all(item == copies[0] for item in copies))
        helper = copies[0].decode('utf-8')
        self.assertIn('before(module, *sorted[at - 1], status.output_addr)', helper)
        self.assertIn('if (a_main != b_main) return a_main;', helper)
        self.assertIn('if (output_changed && ui_home_module_content != ui_home_content)', helper)
        self.assertIn('lv_obj_scroll_to_y(ui_home_module_content, 0, LV_ANIM_OFF)', helper)
        for name in NAMES:
            source = (ROOT/'Module'/name/(name+'.ino')).read_text(encoding='utf-8-sig')
            layout = function(source, 'lv_layout_home_cards')
            self.assertLess(layout.index('if (show_jbc) place('),
                            layout.index('lv_layout_module_home_cards('))

    def test_alarm_list_has_same_bounds_as_module_list(self):
        import re
        for name in NAMES:
            sketch = (ROOT / 'Module' / name / (name + '.ino')).read_text(encoding='utf-8-sig')
            for setter in ('pos', 'size'):
                module = re.search(r'lv_obj_set_' + setter + r'\(ui_module_list, ([\d, ]+)\)', sketch).group(1)
                alarm = re.search(r'lv_obj_set_' + setter + r'\(ui_alarm_list, ([\d, ]+)\)', sketch).group(1)
                self.assertEqual(module, alarm, name)

    def test_local_connection_fault_is_decoded_by_module_type(self):
        for name in NAMES:
            with self.subTest(display=name):
                sketch = (ROOT / 'Module' / name / (name + '.ino')).read_text(encoding='utf-8-sig')
                decoder = function(sketch, 'fault_name')
                self.assertIn('module_type == MODULE_UNIVERSAL_RS232 || module_type == MODULE_MODBUS_RTU', decoder)
                self.assertIn('add_tr("Local connection disconnected", "Lokale Verbindung getrennt")', decoder)
                self.assertIn('if (value & 0x0100) add_tr("No speed feedback"', decoder)
                self.assertIn('case DISPLAY_ALARM_OUTPUT_FAULT: return fault_name(value, type);', sketch)
                self.assertIn('fault_name(m.output_fault | m.io_faults, m.type)', sketch)

    def test_health_and_bar_helpers_are_shared_without_transport_side_effects(self):
        helpers = [(ROOT / 'Module' / name / 'src/OfeDisplayModuleCardsUi.inc.h').read_bytes() for name in NAMES]
        self.assertTrue(all(helper == helpers[0] for helper in helpers))
        text = helpers[0].decode('utf-8')
        for forbidden in ('bus.send(', 'queue_display_event(', 'lv_anim_start(', 'Preferences', 'WiFi.'):
            self.assertNotIn(forbidden, text)
        self.assertIn('uint32_t(now - received) <= 10000U', text)
        self.assertIn('i < capacity', text)
        self.assertNotIn('FAST_FLAG_ERROR_PENDING', text)
        self.assertIn('status.master_alarm_critical_mask & (1U << i)', text)

    def test_all_lists_use_actual_target_progress_and_reset_widgets_on_rebuild(self):
        for name in NAMES:
            with self.subTest(display=name):
                sketch = (ROOT / 'Module' / name / (name + '.ino')).read_text(encoding='utf-8-sig')
                update = function(sketch, 'lv_update_module_list')
                self.assertIn('ofe_module_cards::row_height(row_is_updating)', update)
                self.assertIn('ofe_module_cards::row_progress(ui_module_row_progress[i], ui_module_rows[i], row_is_updating, status.update_progress)', update)
                self.assertIn('ofe_module_cards::severity(m, true)', update)
                self.assertIn('row_y += height + 6;', update)
                self.assertIn('module_summaries[i].valid) ofe_module_cards::create_row(i)', update)
                self.assertIn('ui_module_row_progress[i] = nullptr;', function(sketch, 'lv_create_app_screens'))
                self.assertIn('lv_obj_get_y(ui_module_rows[(uint8_t)idx])', function(sketch, 'bus_update_scroll_to_target'))
                target = function(sketch, 'bus_update_is_for_addr')
                self.assertIn('status.update_target == addr', target)
                self.assertNotIn('ADDR_MASTER', target)

    def test_bars_allocate_only_for_updates_and_do_not_animate(self):
        helper = (ROOT / 'Module/DisplayModule_800x480/src/OfeDisplayModuleCardsUi.inc.h').read_text()
        self.assertIn('if (updating && !bar)', helper)
        self.assertIn('lv_obj_set_flag(bar, LV_OBJ_FLAG_HIDDEN, !updating)', helper)
        self.assertIn('progress > 100 ? 100 : progress, LV_ANIM_OFF', helper)
        self.assertIn('lv_obj_remove_flag(bar, LV_OBJ_FLAG_CLICKABLE)', helper)


if __name__ == '__main__':
    unittest.main()
