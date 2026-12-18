import sys
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from tools.benchmarks import prepare_p4_rgb_pipeline_trial as trial
from tools.benchmarks.p4_tile_trial import TILE_CLI


class TileTrialTests(unittest.TestCase):
    def test_only_bounded_tile_policy_and_diagnostics_change(self):
        reference = trial.generated_files(phase_trial=True)
        files = trial.generated_files(tile_trial=True)
        changed = {'DisplayP4TimingTrial.ino', 'src/P4TileTrial.h', 'pipeline-trial-manifest.json'}
        for name in set(reference) | set(files):
            if name not in changed:
                self.assertEqual(reference[name], files[name], name)
        source = files['DisplayP4TimingTrial.ino'].decode()
        self.assertIn('#define LVGL_DRAW_BUFFER_LINES_FAST 80', source)
        self.assertEqual(source.count('display_wifi.drawBufferReserve() + ofe_p4_tiles::late_startup_reserve'), 2)
        self.assertIn('if (lvgl_buf_pixels > screen_w * 60U)', source)
        self.assertIn('static bool p4_timing_enabled = false;', source)
        self.assertEqual(source.count('P4 RESET: reason='), 2)
        guarded = source.split('const bool ui_diagnostic =', 1)[1].split('DiagnosticLock', 1)[0]
        self.assertIn('!strncmp(command, "rgbtiles ", 9)', guarded)
        self.assertIn('!status.developer_mode || display_benchmark.active', TILE_CLI)
        self.assertLess(TILE_CLI.index('gfx->syncDrain()'), TILE_CLI.index('lv_display_set_buffers('))
        self.assertLess(TILE_CLI.index('RUNTIME_RESERVE'), TILE_CLI.index('lv_display_set_buffers('))
        self.assertNotIn('alloc(', TILE_CLI)
        self.assertNotIn('free(', TILE_CLI)
        self.assertNotIn('esp_lcd', TILE_CLI)
        self.assertIn('lv_obj_invalidate(lv_screen_active())', TILE_CLI)
        self.assertEqual(trial.trial_paths(tile_trial=True)[:2], trial.trial_paths(phase_trial=True)[:2])
        self.assertNotEqual(trial.trial_paths(tile_trial=True)[2:], trial.trial_paths(phase_trial=True)[2:])


if __name__ == '__main__':
    unittest.main()
