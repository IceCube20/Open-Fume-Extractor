"""Automatic logging must not gate measurement, manual queries or benchmarks."""
from pathlib import Path
import unittest
from tools.tests.display_ui_invariants import function

ROOT = Path(__file__).resolve().parents[2]
BOARDS = ('DisplayModule_320x480', 'DisplayModule_ST7796_320x480', 'DisplayModule_800x480', 'DisplayModule_P4_800x480')


class DisplayPerfLogTests(unittest.TestCase):
    def test_helpers_identical_and_no_persistence(self):
        for name in ('OfeDisplayPerfLog.h', 'OfeDisplayPerfLogCli.inc.h'):
            copies = [(ROOT/'Module'/board/'src'/name).read_bytes() for board in BOARDS]
            self.assertTrue(all(copy == copies[0] for copy in copies))
        header = (ROOT/'Module'/BOARDS[0]/'src/OfeDisplayPerfLog.h').read_text()
        self.assertIn('std::atomic<bool> enabled_{false}', header)
        for forbidden in ('putBool', 'putBytes', 'malloc(', 'new ', 'delay(', 'Preferences.h'):
            self.assertNotIn(forbidden, header)

    def test_only_automatic_print_is_guarded(self):
        for board in BOARDS:
            text = (ROOT/'Module'/board/(board+'.ino')).read_text()
            name = 'perf_report_if_due' if '320x480' in board else 'perf_finish_window_if_due'
            report = function(text, name)
            guard = 'if (display_perf_log.enabled()) '
            self.assertEqual(report.count(guard), 1)
            before, after = report.split(guard)
            self.assertNotIn('display_perf_log', before)
            self.assertNotIn('return', after)
            self.assertIn('"SMALL PERF:' if '320x480' in board else '"LVGL PERF:', after)
            self.assertIn('perf_window_start_ms = now;' if '320x480' in board else 'perf_window_ms = now_ms;', after)
            self.assertIn('perf_lvgl_frames = 0;' if '320x480' in board else 'perf_frames = 0;', after)
            manual = function(text, 'serial_cli_print_perf')
            self.assertNotIn('display_perf_log', manual)
            self.assertIn('debug_printf(', manual)

    def test_cli_control_precedes_gui_lock(self):
        for board in BOARDS:
            text = (ROOT/'Module'/board/(board+'.ino')).read_text()
            cli = function(text, 'serial_cli_execute')
            self.assertLess(cli.index("*p = (char)(*p - 'A' + 'a')"), cli.index('serial_cli_perf_auto(command)'))
            self.assertLess(cli.index('serial_cli_perf_auto(command)'), cli.index('OfeDisplayGuiTask::DiagnosticLock'))
            help_text=function(text,'serial_cli_print_help')
            self.assertIn('perf auto [state]',help_text)
            self.assertIn('state: on|off|status',help_text)
            self.assertIn('!strcmp(command, "perf")', cli)


if __name__ == '__main__':
    unittest.main()
