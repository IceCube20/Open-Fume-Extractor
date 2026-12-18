"""Keep the newly audited boundaries consistent across canonical variants."""
from pathlib import Path
import unittest
from display_ui_invariants import function

ROOT = Path(__file__).resolve().parents[2]


class RuntimeAuditSourceTests(unittest.TestCase):
    def test_module_ota_checks_length_before_write_and_finalize(self):
        for module in ('FanIoModule', 'FanIoProModule', 'JbcBusModule', 'JbcUsbModule',
                       'WellerZeroSmogModule', 'UniversalRs232Module', 'ModbusRtuModule'):
            source = (ROOT/'Module'/module/(module + '.ino')).read_text(encoding='utf-8-sig')
            prefix = 'rs485' if module in ('JbcBusModule', 'JbcUsbModule') else 'handle'
            chunk = function(source, prefix + '_fw_chunk')
            end = function(source, prefix + '_fw_end')
            with self.subTest(module=module):
                self.assertLess(chunk.index('n > fw_update_size - offset'), chunk.index('fw_update_buffer_append('))
                self.assertIn('n <= fw_update_offset - offset', chunk)
                self.assertLess(end.index('fw_update_offset != fw_update_size'), end.index('fw_update_buffer_flush()'))
                self.assertIn('Update.end(fw_update_size == 0)', end)
                self.assertIn('if (!ok) fw_update_abort_local();', end)

    def test_display_pages_validate_before_any_cache_change(self):
        validators = []
        for module in ('DisplayModule_320x480', 'DisplayModule_ST7796_320x480',
                       'DisplayModule_800x480', 'DisplayModule_P4_800x480'):
            source = (ROOT/'Module'/module/(module + '.ino')).read_text(encoding='utf-8-sig')
            validators.append(function(source, 'valid_display_module_list'))
            handler = function(source, 'handle_display_module_list')
            with self.subTest(module=module):
                self.assertLess(handler.index('valid_display_module_list(req)'), handler.index('module_total ='))
                self.assertNotIn('p + 8 > req.len', source)
                self.assertIn('p + 9 > req.len', handler)
        self.assertEqual(len(set(validators)), 1)

    def test_local_rx_is_bounded_and_backlog_is_not_an_idle_boundary(self):
        for module in ('UniversalRs232Module', 'ModbusRtuModule'):
            source = (ROOT/'Module'/module/(module + '.ino')).read_text(encoding='utf-8-sig')
            rx = function(source, 'localBusPoll')
            with self.subTest(module=module):
                self.assertIn('uint16_t budget = 256;', rx)
                self.assertIn('while (budget-- && LOCAL.available())', rx)
                self.assertIn('if (!LOCAL.available() && rx_packet_len', rx)


if __name__ == '__main__':
    unittest.main()
