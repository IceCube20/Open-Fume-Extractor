"""Prevent the decoded -O3 dispatcher stack regression on all display variants.

These are source-boundary checks, not a replacement for Xtensa/RISC-V stack
measurements after compiling with the user's actual SDK.
"""
from pathlib import Path
import unittest

from tools.tests.display_ui_invariants import function

ROOT = Path(__file__).resolve().parents[2]
NAMES = ('DisplayModule_320x480', 'DisplayModule_ST7796_320x480',
         'DisplayModule_800x480', 'DisplayModule_P4_800x480')


class DisplayStackTests(unittest.TestCase):
    def test_packet_replies_are_outlined_not_shared_scratch(self):
        for name in NAMES:
            with self.subTest(display=name):
                source = (ROOT/'Module'/name/(name+'.ino')).read_text(encoding='utf-8-sig')
                for symbol in ('send_status_response', 'send_display_settings_response'):
                    declaration = f'static void {symbol}(const Frame& req, Status s) __attribute__((noinline));'
                    self.assertEqual(source.count(declaration), 1)
                    self.assertLess(source.index('using namespace jbc_rs485;'), source.index(declaration))
                    self.assertLess(source.index(declaration), source.index('#include "src/OfeDisplayValueStreamState.h"'))
                    body = function(source, symbol)
                    self.assertLess(source.index(declaration), source.index(body))
                    self.assertIn('  Frame resp;', body)
                    self.assertNotIn('static Frame', body)
                    self.assertNotIn('malloc', body)
                dispatch = function(source, 'handle_frame')
                self.assertIn('TransportGuard detail_guard', dispatch)
                self.assertIn('if (display_wifi.handleConfig(req)) return;', dispatch)

    def test_wifi_config_snapshot_stays_outside_dispatch_frame(self):
        for name in NAMES:
            with self.subTest(display=name):
                wifi = (ROOT/'Module'/name/'src/OfeDisplayWifi.h').read_text(encoding='utf-8-sig')
                self.assertIn('__attribute__((noinline)) bool handleConfig(', wifi)
                handler = wifi[wifi.index('bool handleConfig('):wifi.index('static uint32_t configHash(')]
                self.assertIn('if (request.cmd!=CMD_DISPLAY_CONFIG) return false;', handler)
                self.assertIn('link_->send(response); return true;', handler)


if __name__ == '__main__':
    unittest.main()
