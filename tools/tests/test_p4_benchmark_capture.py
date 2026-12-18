import contextlib
import io
from pathlib import Path
import runpy
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

SCRIPT = Path(__file__).resolve().parents[1] / 'benchmarks/capture_p4_benchmark.py'


class CaptureTests(unittest.TestCase):
    def run_capture(self, *, firmware='1.0.36RC-TileTrial', reject=False, fps=28.6, reset=False,
                    tiles=(80,), events=None, wrong_event_report=False):
        class FakeSerial:
            def __init__(self):
                self.lines, self.commands, self.statuses = [], [], 0
                self.closed = False
                self.opens = 0
                self.event_mode = None

            def open(self):
                self.opens += 1

            def close(self):
                self.closed = True

            def reset_input_buffer(self):
                pass

            def flush(self):
                pass

            def write(self, data):
                command = data.decode().strip()
                self.commands.append(command)
                if command == 'status':
                    self.statuses += 1
                    uptime = 3 if reset and self.statuses > 1 else 100
                    self.lines.append(f'STATUS FW={firmware} addr=0x41 uptime={uptime}s MCU=online\n')
                elif command.startswith('rgbtiles'):
                    selected = command.split()[1]
                    self.lines.append('P4 TILES: unavailable size\n' if reject else f'P4 TILES: active={selected} capacity=80 lines\n')
                elif command.startswith('rgbtiming'):
                    self.lines.append('P4 TIME selection=off (RAM only)\n')
                elif command.startswith('p4events'):
                    self.event_mode = command.split()[1]
                    self.lines.append(f'P4 EVENTS selection={self.event_mode} (RAM only)\n')
                elif command == 'rgbbench':
                    self.lines.extend(['DISPLAY BENCHMARK STARTED: 12 seconds\n',
                                       f'DISPLAY BENCHMARK: {fps:.1f} LVGL fps, 56.7 Hz scan\n'])
                    if self.event_mode is not None:
                        mode = int(self.event_mode == 'on') ^ int(wrong_event_report)
                        self.lines.append(f'P4 EVENTS: enabled={mode} examined=40 skipped=20 forwarded=60\n')
                    self.lines.append('RGB COPY: mode=direct\n')
                    if reset:
                        self.lines.append('APP SERIAL ONLINE: CDC_ON_BOOT=1\n')

            def readline(self):
                return (self.lines.pop(0) if self.lines else '').encode()

        serial = FakeSerial()
        tick = [0.0]

        def clock():
            tick[0] += 0.1
            return tick[0]

        with tempfile.TemporaryDirectory() as temp:
            log = Path(temp) / 'capture.log'
            expected = '1.0.37RC-EventTrial' if events is not None else '1.0.36RC-TileTrial'
            argv = [str(SCRIPT), '--port', 'TEST', '--firmware', expected,
                    '--mode', 'off', '--observe-seconds', '1', '--log', str(log)]
            if events is not None:
                for mode in events:
                    argv.extend(['--events', mode])
            else:
                for size in tiles:
                    argv.extend(['--tiles', str(size)])
            error = None
            with patch.object(sys, 'argv', argv), \
                 patch.dict(sys.modules, {'serial': SimpleNamespace(Serial=lambda **kw: serial),
                                          'time': SimpleNamespace(monotonic=clock)}), \
                 contextlib.redirect_stdout(io.StringIO()):
                try:
                    runpy.run_path(str(SCRIPT), run_name='__main__')
                except RuntimeError as caught:
                    error = str(caught)
            output = log.read_text()
        self.assertTrue(serial.closed)
        self.assertEqual(serial.opens, 1)
        return serial.commands, output, error

    def test_exact_firmware_and_bounded_selection_before_benchmark(self):
        commands, output, error = self.run_capture()
        self.assertIsNone(error)
        self.assertEqual(commands, ['status', 'rgbtiles 80', 'rgbtiming off', 'rgbbench', 'status'])
        self.assertIn('RGB COPY:', output)

    def test_wrong_version_and_unavailable_capacity_never_start_benchmark(self):
        commands, _, error = self.run_capture(firmware='1.0.35RC-PhaseTrial')
        self.assertEqual(commands, ['status'])
        self.assertIn('Expected', error)
        commands, _, error = self.run_capture(reject=True)
        self.assertNotIn('rgbbench', commands)
        self.assertIn('rejected tile', error)

    def test_ordered_comparison_keeps_one_connection(self):
        commands, output, error = self.run_capture(tiles=(60, 64, 64, 60))
        self.assertIsNone(error)
        self.assertEqual([x for x in commands if x.startswith('rgbtiles')],
                         ['rgbtiles 60', 'rgbtiles 64', 'rgbtiles 64', 'rgbtiles 60'])
        self.assertEqual(commands.count('rgbbench'), 4)
        self.assertEqual(output.count('DISPLAY BENCHMARK:'), 4)

    def test_bad_timing_and_restarts_remain_in_log_and_fail(self):
        _, output, error = self.run_capture(fps=0)
        self.assertIn('0.0 LVGL fps', output)
        self.assertIn('Unusable', error)
        _, output, error = self.run_capture(reset=True)
        self.assertIn('APP SERIAL ONLINE:', output)
        self.assertIn('uptime=3s', output)
        self.assertIn('Restart/panic', error)

    def test_event_comparison_and_wrong_treatment_detection(self):
        commands, output, error = self.run_capture(firmware='1.0.37RC-EventTrial', events=('off', 'on', 'on', 'off'))
        self.assertIsNone(error)
        self.assertEqual([x for x in commands if x.startswith('p4events')],
                         ['p4events off', 'p4events on', 'p4events on', 'p4events off'])
        self.assertEqual(output.count('P4 EVENTS: enabled='), 4)
        commands, output, error = self.run_capture(firmware='1.0.37RC-EventTrial', events=('on',), wrong_event_report=True)
        self.assertIn('comparison invalid', error)
        self.assertEqual(commands.count('rgbbench'), 1)


if __name__ == '__main__':
    unittest.main()
