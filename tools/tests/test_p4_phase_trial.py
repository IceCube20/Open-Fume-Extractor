import contextlib
import hashlib
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile

ROOT = Path(__file__).resolve().parents[2]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))
from tools.benchmarks import prepare_p4_rgb_pipeline_trial as trial


class P4PhaseTests(unittest.TestCase):
    def test_only_diagnostic_categories_and_version_change(self):
        reference = trial.generated_files(timing_trial=True)
        phase = trial.generated_files(phase_trial=True)
        altered = {'DisplayP4TimingTrial.ino', 'src/P4TimingRecorder.h', 'src/P4DrawTiming.cpp',
                   'src/P4PhaseWrappers.inc.h', 'pipeline-trial-manifest.json'}
        for name in set(reference) | set(phase):
            if name not in altered:
                self.assertEqual(reference[name], phase[name], name)
        source = phase['DisplayP4TimingTrial.ino'].decode()
        source = source.replace('#define OFE_MODULE_FW_PATCH 35', '#define OFE_MODULE_FW_PATCH 33')
        source = source.replace('RC-PhaseTrial', 'RC-TimingTrial')
        source = source.replace('  Serial.println("P4 PHASE: layout/tasks/events/memory/cache; original renderer unchanged");\n', '')
        source = source.replace(trial.PHASE_BENCH_CLI, '')
        source = source.replace(' || !strcmp(command, "rgbbench");', ';')
        self.assertEqual(source.encode(), reference['DisplayP4TimingTrial.ino'])
        diagnostic = phase['DisplayP4TimingTrial.ino'].decode().split('  const bool ui_diagnostic =', 1)[1]
        self.assertLess(diagnostic.index('!strcmp(command, "rgbbench")'),
                        diagnostic.index('OfeDisplayGuiTask::DiagnosticLock ui_lock'))
        self.assertIn('display_benchmark_open_event(nullptr)', trial.PHASE_BENCH_CLI)
        self.assertIn('display_benchmark_start_event(nullptr)', trial.PHASE_BENCH_CLI)
        self.assertIn('fw_update_active || status.update_active', trial.PHASE_BENCH_CLI)
        self.assertIn('!status.developer_mode', trial.PHASE_BENCH_CLI)
        self.assertEqual(phase['src/P4DrawTiming.cpp'],
                         reference['src/P4DrawTiming.cpp'] + b'\n#include "P4PhaseWrappers.inc.h"\n')
        self.assertEqual(len(set(trial.PHASE_WRAPS)), 11)
        wrapper = phase['src/P4PhaseWrappers.inc.h'].decode()
        for name in trial.PHASE_WRAPS:
            self.assertEqual(wrapper.count(', ' + name + ','), 1)
        self.assertIn('return __real_##function arguments;', wrapper)
        self.assertIn('std::is_same<decltype(&function)', wrapper)
        self.assertNotIn('lv_obj_set_', wrapper)
        self.assertNotIn('esp_cache_msync', wrapper)
        header = phase['src/P4TimingRecorder.h'].decode()
        self.assertIn('max_depth = 32', header)
        self.assertIn('Kind::Count), "Phase name table changed"', header)
        for name in ('layout', 'task-add', 'task-finalize', 'dispatch', 'cache-flush',
                     'cache-invalidate', 'events', 'memory'):
            self.assertIn('"' + name + '"', header)
        # A mutable sketch/cache is shared, but image output and version are not.
        self.assertEqual(trial.trial_paths(timing_trial=True)[:2], trial.trial_paths(phase_trial=True)[:2])
        self.assertNotEqual(trial.trial_paths(timing_trial=True)[2:], trial.trial_paths(phase_trial=True)[2:])

    def test_reference_archive_is_verified_before_working_source_can_change(self):
        with tempfile.TemporaryDirectory() as temp:
            source = Path(temp) / 'DisplayP4TimingTrial'
            delivery = Path(temp) / 'delivery'
            source.mkdir()
            delivery.mkdir()
            original = b'confirmed reference source\n'
            image = b'confirmed reference firmware'
            (source / 'reference.ino').write_bytes(original)
            (delivery / 'DisplayP4TimingTrial.ino.bin').write_bytes(image)
            manifest = {'version': trial.TIMING_VERSION, 'files_sha256': {
                'reference.ino': hashlib.sha256(original).hexdigest()}}
            record = {'version': trial.TIMING_VERSION, 'files': {
                'DisplayP4TimingTrial.ino.bin': hashlib.sha256(image).hexdigest()}}
            (source / 'pipeline-trial-manifest.json').write_text(json.dumps(manifest))
            (delivery / 'build-verification.json').write_text(json.dumps(record))
            paths = (source, Path(temp) / 'build', delivery, trial.TIMING_VERSION)
            with patch.object(trial, 'trial_paths', return_value=paths), \
                 patch.object(trial, 'TIMING_REFERENCE_SHA256', hashlib.sha256(image).hexdigest()), \
                 contextlib.redirect_stdout(io.StringIO()):
                trial.archive_timing_reference()
                archive = delivery / ('reference-' + trial.TIMING_VERSION + '.zip')
                before = archive.read_bytes()
                (source / 'reference.ino').write_bytes(b'new phase source')
                (delivery / 'DisplayP4TimingTrial.ino.bin').write_bytes(b'new phase image')
                trial.archive_timing_reference()
                self.assertEqual(archive.read_bytes(), before)
                with zipfile.ZipFile(archive) as snapshot:
                    contents = {name: snapshot.read(name) for name in snapshot.namelist()}
                self.assertEqual(contents['source/reference.ino'], original)
                self.assertEqual(contents['firmware/DisplayP4TimingTrial.ino.bin'], image)
                contents['firmware/DisplayP4TimingTrial.ino.bin'] = b'corrupt'
                with zipfile.ZipFile(archive, 'w') as snapshot:
                    for name, data in contents.items():
                        snapshot.writestr(name, data)
                with self.assertRaisesRegex(ValueError, 'Archived reference checksum changed'):
                    trial.archive_timing_reference()


if __name__ == '__main__':
    if len(sys.argv) == 3 and sys.argv[1] == '--emit-header':
        Path(sys.argv[2]).write_bytes(trial.phase_recorder_header())
    else:
        unittest.main()
