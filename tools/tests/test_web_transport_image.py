import importlib.util
from pathlib import Path
import struct
import contextlib
import io
import json
import tempfile
import unittest
from unittest.mock import patch

SPEC = importlib.util.spec_from_file_location('web_transport_image', Path(__file__).with_name('check_web_transport_image.py'))
checker = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(checker)


class ImageBoundaryTests(unittest.TestCase):
    def test_failed_check_invalidates_previous_success_report(self):
        with tempfile.TemporaryDirectory() as directory:
            build = Path(directory)
            report = build/'web-transport-verification.json'
            report.write_text('{"verified":true,"distribution_allowed":true}')
            with patch.object(checker, 'verify', side_effect=ValueError('image too large')), \
                 patch('sys.argv', ['check', str(build), '--board', 's3', '--https']), \
                 contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit) as error:
                checker.main()
            self.assertEqual(error.exception.code, 1)
            result = json.loads(report.read_text())
            self.assertFalse(result['verified'])
            self.assertFalse(result['distribution_allowed'])
            self.assertEqual(result['error'], 'image too large')

    def test_modes_capacity_chip_and_source_freshness(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            build = root/'build'
            source = root/'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'
            built = build/'sketch/src'
            source.mkdir(parents=True)
            built.mkdir(parents=True)
            for file in checker.SOURCES:
                text = ('#define MASTER_FW_MAJOR 2\n#define MASTER_FW_MINOR 1\n#define MASTER_FW_PATCH 60\n'
                        if file == 'MasterBuildConfig.h' else '// fixture\n')
                (source/file).write_text(text)
                (built/file).write_text('#line 1 "fixture"\n'+text)
            (build/'partitions.csv').write_text('app0,app,ota_0,0x10000,0x1000\napp1,app,ota_1,0x20000,0x1000\n')
            image = bytearray(24)
            image[0] = 0xe9
            image[3] = 0x40
            struct.pack_into('<H', image, 12, 9)
            image += b'OFE_FW_SIG:v1;target=MASTER;version=2.1.60RC-Developer;'
            binary = build/'OpenFumeExtractorMCU_S3.ino.bin'
            binary.write_bytes(image)
            with patch.object(checker, 'ROOT', root):
                self.assertEqual(checker.verify(build, 's3', False)['ota_slot_bytes'], 4096)
                with self.assertRaisesRegex(ValueError, 'HTTP/HTTPS'):
                    checker.verify(build, 's3', True)
                binary.write_bytes(image+checker.MARKER)
                self.assertEqual(checker.verify(build, 's3', True)['protocol'], 'https')
                binary.write_bytes(image+b'x'*4096)
                with self.assertRaisesRegex(ValueError, 'OTA slots'):
                    checker.verify(build, 's3', False)
                image[12] = 18
                binary.write_bytes(image)
                with self.assertRaisesRegex(ValueError, 'chip mismatch'):
                    checker.verify(build, 's3', False)
                image[12] = 9
                binary.write_bytes(image)
                (built/'WebTlsConfig.h').write_text('// old source')
                with self.assertRaisesRegex(ValueError, 'Stale build source'):
                    checker.verify(build, 's3', False)
