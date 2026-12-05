from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]


class ResetReasonTests(unittest.TestCase):
    def test_all_mcu_profiles_expose_sdk_reason_without_runtime_monitor(self):
        for name in ('OpenFumeExtractorMCU_S3', 'OpenFumeExtractorMCU_P4', 'OpenFumeExtractorMCU_P4_POE'):
            with self.subTest(mcu=name):
                folder = ROOT/'OpenFumeExtractorMaster'/name
                sketch = (folder/(name+'.ino')).read_text(encoding='utf-8-sig')
                self.assertLess(sketch.index('#include "src/MasterResetReason.h"'), sketch.index('#include "src/WebStatus.inc.h"'))
                setup = (folder/'src/MasterSetup.inc.h').read_text(encoding='utf-8-sig')
                self.assertLess(setup.index('[BOOT] reset='), setup.index('web_begin();'))
                status = (folder/'src/WebStatus.inc.h').read_text(encoding='utf-8-sig')
                self.assertIn('ofe_reset::appendJson(json);', status)
                self.assertIn('id="master_reset"', status)
                helper = (folder/'src/MasterResetReason.h').read_text()
                for unwanted in ('Preferences', 'malloc(', 'new ', 'xTaskCreate', 'esp_restart(', 'register_shutdown_handler'):
                    self.assertNotIn(unwanted, helper)
