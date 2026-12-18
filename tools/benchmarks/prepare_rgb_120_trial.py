"""Generate a rotated, PARTIAL RGB memory-clock trial; never alter production."""
import argparse
import hashlib
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
PRODUCTION = ROOT / 'Module/DisplayModule_800x480'
TRIAL = Path(__file__).parent / 'DisplayRgb120Trial'


def patch_source(text):
    anchor = '#include <Arduino.h>'
    if text.count(anchor) != 1:
        raise ValueError('Production include anchor changed')
    text = text.replace(anchor, anchor + '''
#if !defined(CONFIG_SPIRAM_SPEED_120M) || CONFIG_SPIRAM_SPEED != 120 || \
    !defined(CONFIG_ESPTOOLPY_FLASHFREQ_120M) || \
    !defined(CONFIG_SPIRAM_MODE_OCT) || \
    !defined(CONFIG_SPIRAM_TIMING_TUNING_POINT_VIA_TEMPERATURE_SENSOR)
#error "RGB 120 trial requires the rebuilt 120 MHz Octal/Flash SDK with temperature tuning"
#endif
''', 1)
    text, count = re.subn(r'(#define OFE_MODULE_FW_PATCH )(\d+)',
                         lambda m: m[1] + str(int(m[2]) + 2), text, count=1)
    if count != 1:
        raise ValueError('Production version anchor changed')
    anchor = '#if OFE_RGB_RENDER_DIAGNOSTICS\n#define OFE_MODULE_FW_SUFFIX "RC-Diag"'
    if text.count(anchor) != 1:
        raise ValueError('Production suffix anchor changed')
    text = text.replace(anchor, '#if defined(OFE_RGB_120_TRIAL)\n'
                        '#define OFE_MODULE_FW_SUFFIX "RC-Psram120Trial"\n'
                        '#elif OFE_RGB_RENDER_DIAGNOSTICS\n#define OFE_MODULE_FW_SUFFIX "RC-Diag"', 1)
    anchor = '  serial_console_begin();'
    if text.count(anchor) != 1:
        raise ValueError('Production serial startup anchor changed')
    return text.replace(anchor, anchor + '\n  Serial.println("RGB MEMORY TRIAL: configured PSRAM=120 MHz, Flash=120 MHz; '
                        'temperature tuning=ON; PARTIAL rotation=180; PCLK=16 MHz");', 1)


def generated_files():
    outputs = {}
    for source in sorted(list(PRODUCTION.iterdir()) + list((PRODUCTION / 'src').rglob('*'))):
        relative = source.relative_to(PRODUCTION)
        if (not source.is_file() or source.is_symlink() or
                any(p in ('build', '__pycache__') for p in relative.parts) or
                'privateconfig' in source.name.lower() or
                source.suffix.lower() not in ('.ino', '.h', '.c', '.cpp', '.csv')):
            continue
        name, data = relative.as_posix(), source.read_bytes()
        if name == 'DisplayModule_800x480.ino':
            name, data = 'DisplayRgb120Trial.ino', patch_source(data.decode('utf-8-sig')).encode()
        outputs[name] = data
    outputs['SproutIcon.h'] = (PRODUCTION.parent / 'DisplayModule_320x480/SproutIcon.h').read_bytes()
    outputs['build_opt.h'] += (b'\n-DOFE_RGB_120_TRIAL=1\n-DDISPLAY_ROTATION=2\n'
                              b'-DDISPLAY_RGB_PCLK_HZ=16000000\n')
    manifest = {
        'experimental': True, 'flashed': False,
        'source_sha256': hashlib.sha256((PRODUCTION / 'DisplayModule_800x480.ino').read_bytes()).hexdigest(),
        'configuration': 'PARTIAL / 180 degrees / PCLK16 / PSRAM120 / Flash120 / temperature tuning',
        'files_sha256': {name: hashlib.sha256(data).hexdigest() for name, data in outputs.items()},
    }
    outputs['memory-trial-manifest.json'] = (json.dumps(manifest, indent=2) + '\n').encode()
    return outputs


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    for name, data in generated_files().items():
        destination = TRIAL / name
        if args.check:
            if not destination.is_file() or destination.read_bytes() != data:
                raise SystemExit('120 MHz trial is stale: ' + name)
        elif not destination.exists() or destination.read_bytes() != data:
            destination.parent.mkdir(parents=True, exist_ok=True)
            destination.write_bytes(data)
    print('PASS: isolated 180-degree PARTIAL / 120 MHz trial ' + ('verified' if args.check else 'prepared'))
