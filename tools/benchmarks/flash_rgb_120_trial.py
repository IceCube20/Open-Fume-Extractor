"""Explicit USB upload of the experimental S3 RGB120 image; preserve NVS/settings."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def command(port):
    output = ROOT / 'firmware-tests/DisplayRgb120Trial'
    record = json.loads((output / 'build-verification.json').read_text())
    if record.get('withdrawn'):
        raise ValueError('Withdrawn test build: ' + record.get('withdrawal_reason', 'hardware validation failed'))
    if not record.get('experimental') or record.get('psram_mhz') != 120:
        raise ValueError('Missing experimental 120 MHz build verification')
    esptool = Path.home() / 'AppData/Local/Arduino15/packages/esp32/tools/esptool_py/5.3.1/esptool.exe'
    if not esptool.is_file():
        raise ValueError('Existing esptool 5.3.1 not found')
    files = [('0x0', output / 'DisplayRgb120Trial.ino.bootloader.bin'),
             ('0x8000', output / 'DisplayRgb120Trial.ino.partitions.bin'),
             ('0xe000', output / 'boot_app0.bin'),
             ('0x10000', output / 'DisplayRgb120Trial.ino.bin')]
    result = [str(esptool), '--chip', 'esp32s3', '--port', port, '--baud', '460800',
              '--before', 'default-reset', '--after', 'hard-reset', 'write-flash',
              '--flash-mode', 'keep', '--flash-freq', 'keep', '--flash-size', 'keep']
    for address, path in files:
        data = path.read_bytes()
        if hashlib.sha256(data).hexdigest() != record['files'].get(path.name):
            raise ValueError('Build file changed: ' + path.name)
        if len(data) > {'0x0': 0x8000, '0x8000': 0x1000, '0xe000': 0x2000, '0x10000': 3342336}[address]:
            raise ValueError('File exceeds its flash range: ' + path.name)
        result += [address, str(path)]
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port', required=True, help='USB COM port of the S3 RGB display, NOT the MCU')
    parser.add_argument('--dry-run', action='store_true')
    args = parser.parse_args()
    argv = command(args.port)
    print(subprocess.list2cmdline(argv))
    if not args.dry_run:
        subprocess.run(argv, check=True)
