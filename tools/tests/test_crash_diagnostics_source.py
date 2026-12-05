import importlib.util
import json
from pathlib import Path
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT/'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'


def load_script(name):
    spec = importlib.util.spec_from_file_location('crash_test_'+name, ROOT/'tools/tests'/name)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class CrashDiagnosticsTests(unittest.TestCase):
    def test_normal_build_is_disabled_and_probe_has_bounded_storage(self):
        config = (SRC/'CrashDiagnosticsConfig.h').read_text()
        self.assertIn('#define OFE_CRASH_DIAGNOSTICS_ENABLE 0', config)
        code = (SRC/'MasterTaskHealth.inc.h').read_text()
        self.assertIn('#if OFE_CRASH_DIAGNOSTICS_ENABLE', code)
        self.assertIn('static TaskStatus_t crash_diag_tasks[ofe_task_health::CAPACITY]', code)
        self.assertIn('uxTaskGetSystemState(crash_diag_tasks, CAPACITY, nullptr)', code)
        self.assertIn('no task data consumed', code)
        self.assertIn('uint32_t(task.usStackHighWaterMark) * sizeof(StackType_t)', code)
        for operation in ('malloc(', 'new ', 'realloc(', 'vTaskGetInfo(', 'pcTaskName', 'fopen(', 'abort('):
            self.assertNotIn(operation, code)

    def test_names_are_copied_only_by_the_current_task(self):
        code = (SRC/'TaskHealthDiagnostics.h').read_text()
        self.assertIn('vTaskGetInfo(nullptr, &info, pdFALSE, eInvalid)', code)
        self.assertIn('info.pcTaskName, configMAX_TASK_NAME_LEN', code)
        self.assertIn('portENTER_CRITICAL(&state.mux)', code)
        self.assertIn('state.names.get(handle, id, name)', code)
        for name in ('MasterUsbStorage.cpp', 'MasterUsbMonitor.cpp', 'MqttPublishWorker.h',
                     'MasterStatusLedService.h', 'OfeP4MasterBle.h',
                     'MasterMqtt.inc.h', 'MasterCli.inc.h'):
            with self.subTest(source=name):
                self.assertIn('ofe_task_health::registerCurrent()', (SRC/name).read_text(encoding='utf-8-sig'))

    def test_slow_heap_check_never_runs_from_an_overflow_hook(self):
        code = (SRC/'MasterTaskHealth.inc.h').read_text()
        self.assertIn('due(now, heapAt, HEAP_MS)', code)
        self.assertIn('heap_caps_check_integrity_all(false)', code)
        failure = code[code.index('if (!intact)'):code.index('Serial.printf("[HEAP CHECK] ok=1')]
        self.assertIn('for (;;) vTaskDelay', failure)
        self.assertNotIn('heap_caps_get_', failure)
        self.assertNotIn('vApplicationStackOverflowHook', code)
        self.assertIn('"crash-diag", 6144', code)

    def test_diagnostic_image_is_not_a_normal_release(self):
        module = load_script('check_web_transport_image.py')
        self.assertEqual(module.CRASH_MARKER, b'OFE_CRASH_DIAG:v1;sample-ms=5000;heap-ms=30000;tasks=64;')
        code = (ROOT/'tools/tests/check_web_transport_image.py').read_text()
        self.assertIn('distribution_allowed=not args.crash_diag', code)
        for name in ('CrashDiagnosticsConfig.h', 'TaskHealthDiagnostics.h', 'TaskHealthPolicy.h', 'MasterTaskHealth.inc.h'):
            self.assertIn(name, module.SOURCES)

    def test_preparer_keeps_local_source_and_refuses_overwrite(self):
        module = load_script('prepare_crash_diagnostics.py')
        with tempfile.TemporaryDirectory() as tmp:
            module.ROOT = Path(tmp)
            for board, name in module.NAMES.items():
                source = module.ROOT/'OpenFumeExtractorMaster'/name
                (source/'src').mkdir(parents=True)
                (source/(name+'.ino')).write_text('#include "src/MasterTaskHealth.inc.h"\n')
                (source/'build_opt.h').write_text('-O3\n')
                (source/'src/MasterPrivateConfig.h').write_text('// local-only fixture\n')
                (source/'src/MasterBuildConfig.h').write_text('#define MASTER_FW_MAJOR 2\n#define MASTER_FW_MINOR 1\n#define MASTER_FW_PATCH 70\n')
                (source/'build').mkdir()
                (source/'build/unwanted.h').write_text('not source')
                sketch = module.prepare(board)
                options = (sketch.parent/'build_opt.h').read_text()
                self.assertIn('-DOFE_CRASH_DIAGNOSTICS_ENABLE=1', options)
                self.assertIn('-DOFE_WEB_HTTPS_ENABLE=0', options)
                self.assertEqual((source/'build_opt.h').read_text(), '-O3\n')
                self.assertFalse((sketch.parent/'build').exists())
                manifest = json.loads((sketch.parent/'crash-diagnostics-manifest.json').read_text())
                self.assertEqual(manifest['firmware'], '2.1.70')
                self.assertEqual(sketch.parent.parent.name, 'crash-2.1.70-'+board)
                self.assertTrue(manifest['test_only'] and manifest['private_config_present'])
                self.assertFalse(manifest['publish'])
                self.assertEqual(module.prepare(board, check=True), sketch)
                with self.assertRaises(ValueError):
                    module.prepare(board)
                (sketch.parent/'src/MasterPrivateConfig.h').write_text('// changed locally\n')
                with self.assertRaises(ValueError):
                    module.prepare(board, check=True)


if __name__ == '__main__':
    unittest.main()
