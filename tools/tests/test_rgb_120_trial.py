"""The faster rotated baseline stays separate and requires real SDK libraries."""
import importlib.util
import hashlib
import json
from pathlib import Path
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]


def load(name, relative):
    spec = importlib.util.spec_from_file_location(name, ROOT / relative)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


TRIAL = load('rgb120_generator', 'tools/benchmarks/prepare_rgb_120_trial.py')
SDK = load('rgb120_sdk', 'tools/boards/s3_rgb_120_sdk.py')
FLASH = load('rgb120_flash', 'tools/benchmarks/flash_rgb_120_trial.py')


class Rgb120TrialTests(unittest.TestCase):
    def test_isolated_partial_rotation_and_features(self):
        before = (TRIAL.PRODUCTION / 'DisplayModule_800x480.ino').read_bytes()
        files = TRIAL.generated_files()
        self.assertEqual(before, (TRIAL.PRODUCTION / 'DisplayModule_800x480.ino').read_bytes())
        sketch = files['DisplayRgb120Trial.ino'].decode()
        flags = files['build_opt.h'].decode()
        for expected in ('-DDISPLAY_ROTATION=2', '-DDISPLAY_RGB_PCLK_HZ=16000000'):
            self.assertIn(expected, flags)
        for expected in ('.num_fbs = 1,', 'copy_rgb565_180_internal_direct(',
                         'DISPLAY_LVGL_FULL_REFRESH ? LV_DISPLAY_RENDER_MODE_FULL : LV_DISPLAY_RENDER_MODE_PARTIAL',
                         '#define OFE_MODULE_FW_PATCH 69', '"RC-Psram120Trial"'):
            self.assertTrue(expected in sketch, expected)
        self.assertNotIn('LV_DISPLAY_RENDER_MODE_DIRECT', sketch)
        for name, data in files.items():
            if name.startswith('src/'):
                self.assertEqual(data, (TRIAL.PRODUCTION / name).read_bytes())
        self.assertFalse(any('privateconfig' in name.lower() for name in files))

    def test_fail_closed_on_wrong_sdk_or_source(self):
        sketch = TRIAL.generated_files()['DisplayRgb120Trial.ino'].decode()
        for expected in ('CONFIG_SPIRAM_SPEED != 120', 'CONFIG_ESPTOOLPY_FLASHFREQ_120M',
                         'CONFIG_SPIRAM_TIMING_TUNING_POINT_VIA_TEMPERATURE_SENSOR', '#error'):
            self.assertTrue(expected in sketch, expected)
        with self.assertRaises(ValueError):
            TRIAL.patch_source('not our sketch')

    def test_required_matching_memory_clocks_and_temperature_tuning(self):
        self.assertEqual(SDK.CHANGES['CONFIG_SPIRAM_SPEED'], '120')
        self.assertEqual(SDK.CHANGES['CONFIG_ESPTOOLPY_FLASHFREQ_120M'], 'y')
        self.assertEqual(SDK.CHANGES['CONFIG_LIB_BUILDER_FLASHFREQ'], '"120m"')
        self.assertEqual(SDK.CHANGES['CONFIG_SPIRAM_TIMING_TUNING_POINT_VIA_TEMPERATURE_SENSOR'], 'y')
        self.assertNotIn('CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP', SDK.CHANGES)
        self.assertNotIn('CONFIG_ESP32S3_DATA_CACHE_LINE_SIZE', SDK.CHANGES)

    def test_withdrawn_hardware_failure_cannot_be_flashed(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            output = root / 'firmware-tests/DisplayRgb120Trial'
            output.mkdir(parents=True)
            (output / 'build-verification.json').write_text(json.dumps({
                'withdrawn': True, 'withdrawal_reason': 'Unsupported flash vendor 0x85'
            }))
            with mock.patch.object(FLASH, 'ROOT', root):
                with self.assertRaisesRegex(ValueError, 'Withdrawn test build'):
                    FLASH.command('COM99')

    def test_explicit_upload_preserves_nvs_and_rejects_changed_files(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            output = root / 'firmware-tests/DisplayRgb120Trial'
            output.mkdir(parents=True)
            esptool = root / 'AppData/Local/Arduino15/packages/esp32/tools/esptool_py/5.3.1/esptool.exe'
            esptool.parent.mkdir(parents=True)
            esptool.write_bytes(b'fake tool, never executed')
            names = ('DisplayRgb120Trial.ino.bootloader.bin', 'DisplayRgb120Trial.ino.partitions.bin',
                     'boot_app0.bin', 'DisplayRgb120Trial.ino.bin')
            for name in names:
                (output / name).write_bytes(b'test image')
            record = {'experimental': True, 'psram_mhz': 120,
                      'files': {name: hashlib.sha256(b'test image').hexdigest() for name in names}}
            (output / 'build-verification.json').write_text(json.dumps(record))
            with mock.patch.object(FLASH, 'ROOT', root), mock.patch.object(FLASH.Path, 'home', return_value=root):
                argv = FLASH.command('COM99')
                self.assertEqual(argv.count('write-flash'), 1)
                self.assertNotIn('erase-flash', argv)
                self.assertNotIn('0x9000', argv)
                self.assertEqual([x for x in argv if x.startswith('0x')], ['0x0', '0x8000', '0xe000', '0x10000'])
                (output / names[0]).write_bytes(b'changed')
                with self.assertRaisesRegex(ValueError, 'Build file changed'):
                    FLASH.command('COM99')
                (output / names[0]).write_bytes(b'test image')
                oversize = b'x' * 0x1001
                (output / names[1]).write_bytes(oversize)
                record['files'][names[1]] = hashlib.sha256(oversize).hexdigest()
                (output / 'build-verification.json').write_text(json.dumps(record))
                with self.assertRaisesRegex(ValueError, 'flash range'):
                    FLASH.command('COM99')


if __name__ == '__main__':
    unittest.main()
