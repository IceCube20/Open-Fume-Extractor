from pathlib import Path
import shutil
import subprocess
import unittest

ROOT=Path(__file__).resolve().parents[2]


class Rs485LengthTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('node'),'Node required')
    def test_quality_collector(self):
        subprocess.run([shutil.which('node'),str(ROOT/'tools/tests/test_rs485_length_capture.cjs')],check=True,timeout=30)

    def test_physical_rejection_only_and_safe_export(self):
        for name in ('OpenFumeExtractorMCU_S3','OpenFumeExtractorMCU_P4','OpenFumeExtractorMCU_P4_POE'):
            src=ROOT/'OpenFumeExtractorMaster'/name/'src'
            parser=(src/'bus/Rs485PeripheralBus.cpp').read_text(encoding='utf-8-sig')
            self.assertLess(parser.index('stats_.bad_length++'),parser.index('length_error_callback_(length_error_context_'))
            self.assertLess(parser.index('length_error_callback_(length_error_context_'),parser.index('const uint16_t rx_crc'))
            scheduler=(src/'MasterScheduler.cpp').read_text(encoding='utf-8-sig')
            self.assertIn('link_.setLengthErrorCallback(this,',scheduler)
            capture=(src/'Rs485LengthCapture.h').read_text()
            self.assertIn('CAPACITY = 8',capture)
            self.assertNotIn('malloc',capture)
            self.assertNotIn('stream_.write',capture)
            self.assertIn('header_verified\\\":false',capture)
            web=(src/'WebDiagnostics.inc.h').read_text(encoding='utf-8-sig')
            self.assertIn('parsed > UINT32_MAX',web)
            self.assertIn('scheduler.ofeLengthCapture().appendJson(json, include_length_records, length_after);',web)
            self.assertIn('window.ofeBusQuality.captureQuery()',web)
