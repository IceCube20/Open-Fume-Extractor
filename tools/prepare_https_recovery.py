"""Prepare verified P4-PoE recovery artifacts; never open a port or flash."""
import csv
import hashlib
import json
from pathlib import Path
import struct

import ofe_firmware_sign as signing

ROOT = Path(__file__).resolve().parents[1]


def prepare():
    package = ROOT/'Master und Modul Firmwares Signiert Develope/MCU-P4-POE-2.1.60RC-Developer-HTTPS-TEST.bin'
    key = ROOT/'Open Fume Extractor Signing Key/ofe_ed25519_public.pem'
    info = signing.verify_firmware(key, package)
    if info.target != 'MASTER' or info.version != '2.1.60RC-Developer':
        raise ValueError('Unexpected recovery identity')
    image = package.read_bytes()[:info.image_bytes]
    if (image[0] != 0xe9 or struct.unpack_from('<H', image, 12)[0] != 18 or
            image[3] >> 4 != 5 or struct.unpack_from('<HH', image, 15) != (301, 399)):
        raise ValueError('Not the expected P4-PoE V3 / 32 MiB image')
    build = ROOT/'tools/tests/build-checks/https-2160-poe'
    rows = csv.reader(line for line in (build/'partitions.csv').read_text().splitlines()
                      if line.strip() and not line.lstrip().startswith('#'))
    parts = {row[0].strip(): (int(row[3].strip(), 0), int(row[4].strip(), 0)) for row in rows}
    if parts['app0'] != (0x10000, 0x500000) or parts['otadata'] != (0xe000, 0x2000):
        raise ValueError('Unexpected application/OTA layout')
    boot = (build/'boot_app0.bin').read_bytes()
    installed = Path.home()/'AppData/Local/Arduino15/packages/esp32/hardware/esp32/3.3.12/tools/partitions/boot_app0.bin'
    if len(boot) != parts['otadata'][1] or boot != installed.read_bytes():
        raise ValueError('OTA boot-selection file differs from installed SDK')
    files = {'app-2.1.60-poe.bin': (parts['app0'][0], image), 'boot_app0.bin': (parts['otadata'][0], boot)}
    for name, (offset, data) in files.items():
        owner = 'app0' if name.startswith('app-') else 'otadata'
        start, size = parts[owner]
        if offset != start or len(data) > size:
            raise ValueError('Recovery write exceeds its partition')
        for partition, (other, count) in parts.items():
            if partition != owner and offset < other + count and other < offset + len(data):
                raise ValueError('Recovery overlaps another partition: '+partition)
    target = ROOT/'tools/tests/build-checks/recovery-2160-poe'
    target.mkdir(parents=True, exist_ok=True)
    manifest = dict(prepared_only=True, flashed=False, board='P4-PoE V3.1/V3.2, 32 MiB only',
                    firmware=info.version, requires_device_partition_table_confirmation=True,
                    preserve=['nvs', 'partition table', 'bootloader', 'app1', 'filesystem'],
                    writes=[], nvs_offset=parts['nvs'][0], nvs_size=parts['nvs'][1])
    for name, (offset, data) in files.items():
        path = target/name
        if path.exists() and path.read_bytes() != data:
            raise ValueError('Existing recovery artifact differs: '+name)
        path.write_bytes(data)
        manifest['writes'].append(dict(file=name, offset=hex(offset), bytes=len(data), sha256=hashlib.sha256(data).hexdigest()))
    (target/'manifest.json').write_text(json.dumps(manifest, indent=2)+'\n', encoding='utf-8')
    print(json.dumps(manifest, indent=2))


if __name__ == '__main__':
    prepare()
