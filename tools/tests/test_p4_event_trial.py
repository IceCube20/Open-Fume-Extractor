import hashlib
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from tools.benchmarks import prepare_p4_rgb_pipeline_trial as trial
from tools.benchmarks import p4_event_trial as event


class EventTrialTests(unittest.TestCase):
    def test_scoped_reversible_noop_fast_path(self):
        reference = trial.generated_files(phase_trial=True)
        files = trial.generated_files(event_trial=True)
        changed = {'DisplayP4TimingTrial.ino', 'pipeline-trial-manifest.json',
                   'src/P4PhaseWrappers.inc.h', 'src/P4EventTrial.h',
                   'src/P4EventFastPath.inc.h', 'src/P4NoopEventPolicy.h'}
        for name in set(reference) | set(files):
            if name not in changed:
                self.assertEqual(reference[name], files[name], name)
        source = files['DisplayP4TimingTrial.ino'].decode()
        self.assertIn('#define LVGL_DRAW_BUFFER_LINES_FAST 60', source)
        self.assertIn('static bool p4_timing_enabled = false;', source)
        self.assertNotIn('p4_tile_capacity_bytes', source)
        self.assertEqual(source.count('ofe_p4_events::bindGui();'), 1)
        self.assertEqual(source.count('ofe_p4_events::begin();'), 1)
        self.assertIn('ofe_p4_events::end();\n  if (!display_benchmark.active)', source)
        lock = source.split('const bool ui_diagnostic =', 1)[1].split('DiagnosticLock', 1)[0]
        self.assertIn('!strncmp(command, "p4events ", 9)', lock)
        self.assertIn('!status.developer_mode || display_benchmark.active', event.EVENT_CLI)
        self.assertLess(event.EVENT_CLI.index('gfx->syncDrain()'), event.EVENT_CLI.index('ofe_p4_events::select('))
        policy = files['src/P4NoopEventPolicy.h'].decode()
        for code in ('DRAW_MAIN_BEGIN', 'DRAW_POST_BEGIN', 'DRAW_POST_END'):
            self.assertIn('LV_EVENT_' + code, policy)
        self.assertNotIn('LV_EVENT_DRAW_MAIN_END', policy)
        self.assertNotIn('alloc(', policy)
        self.assertIn('lv_obj_get_event_count(obj) == 0', policy)
        wrapper = files['src/P4EventFastPath.inc.h'].decode()
        self.assertIn('owner == xTaskGetCurrentTaskHandle()', wrapper)
        self.assertIn('return __real_lv_obj_send_event(obj, event, parameter);', wrapper)
        self.assertIn('selected{false}', wrapper)
        self.assertEqual(trial.trial_paths(event_trial=True)[:2], trial.trial_paths(phase_trial=True)[:2])
        self.assertNotEqual(trial.trial_paths(event_trial=True)[2:], trial.trial_paths(phase_trial=True)[2:])

    def test_modified_lvgl_rejects_the_optimization(self):
        with tempfile.TemporaryDirectory() as temp:
            home = Path(temp)
            content = {name: name.encode() for name in event.REVIEWED_LVGL}
            pins = {name: hashlib.sha256(data).hexdigest() for name, data in content.items()}
            for name, data in content.items():
                path = home / 'Documents/Arduino/libraries/lvgl/src' / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)
            with patch.object(Path, 'home', return_value=home), patch.object(event, 'REVIEWED_LVGL', pins):
                event.verify_lvgl()
                (home / 'Documents/Arduino/libraries/lvgl/src/core/lv_obj.c').write_bytes(b'changed handler')
                with self.assertRaisesRegex(ValueError, 'Review no-op event semantics'):
                    event.verify_lvgl()


if __name__ == '__main__':
    unittest.main()
