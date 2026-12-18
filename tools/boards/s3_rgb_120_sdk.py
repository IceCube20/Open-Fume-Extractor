"""Rebuild an isolated 120 MHz S3 SDK from existing pinned sources; never flash/install."""
import argparse
import importlib.util
import json
import os
from pathlib import Path
import re
import shutil
import subprocess

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
SOURCE = Path('C:/esp/ofe-s3-3.2.0-wifi-sram')
WORK = SOURCE / 'rgb-120-v1'
BASE = Path.home() / ('Documents/Arduino/ofe-high-performance-sdk/data/packages/esp32/tools/'
                      'esp32-arduino-libs/idf-release_v5.4-2f7dcd86-v1/esp32s3')
spec = importlib.util.spec_from_file_location('s3_existing_builder', HERE / 's3_wifi_memory_sdk/build.py')
BUILD = importlib.util.module_from_spec(spec)
spec.loader.exec_module(BUILD)
SDK = BUILD.SDK
CHANGES = {
    'CONFIG_IDF_EXPERIMENTAL_FEATURES': 'y',
    'CONFIG_ESPTOOLPY_FLASHFREQ_80M': 'n',
    'CONFIG_ESPTOOLPY_FLASHFREQ_120M': 'y',
    'CONFIG_LIB_BUILDER_FLASHFREQ': '"120m"',
    'CONFIG_SPIRAM_SPEED': '120',
    'CONFIG_SPIRAM_SPEED_80M': 'n',
    'CONFIG_SPIRAM_SPEED_120M': 'y',
    'CONFIG_SPIRAM_TIMING_TUNING_POINT_VIA_TEMPERATURE_SENSOR': 'y',
    'CONFIG_SPIRAM_TIMING_MEASURE_TEMPERATURE_INTERVAL_SECOND': '5',
}
# Kconfig consequences of high-frequency flash / experimental-feature visibility.
DERIVED = {'CONFIG_SPI_FLASH_UNDER_HIGH_FREQ': '1', 'CONFIG_USB_HOST_EXT_PORT_RESET_ATTEMPTS': '1'}


def run(command, env):
    print('+ ' + ' '.join(map(str, command)), flush=True)
    subprocess.run(list(map(str, command)), cwd=SOURCE / 'builder', env=env, check=True)


def prepare():
    SDK.require((SOURCE / '.ofe-s3-sdk-workspace').read_bytes() == SDK.MARKER, 'Unknown source workspace')
    SDK.require(not WORK.is_symlink(), 'Refusing linked output')
    SDK.require(not WORK.exists() or (WORK / '.owned').is_file() or not any(WORK.iterdir()),
                'Preserving unrelated output')
    SDK.owned_file(WORK / '.owned', b'OFE RGB120 SDK experiment v1\n')
    env = BUILD.environment(SOURCE)
    for relative, pin in SDK.PROFILE['sources'].items():
        revision = subprocess.check_output(['git', '-c', 'safe.directory=*', '-C',
                    str(SOURCE / 'builder' / relative), 'rev-parse', 'HEAD'], env=env, text=True).strip()
        SDK.require(revision == pin['commit'], 'Source revision changed: ' + relative)
    original = SDK.parse_config((SOURCE / 'baseline-r5.defaults').read_text())
    defaults = dict(original, **CHANGES)
    data = '\n'.join(f'# {key} is not set' if value == 'n' else f'{key}={value}'
                     for key, value in sorted(defaults.items())) + '\n'
    SDK.owned_file(WORK / 'sdkconfig.defaults', data.encode())
    return env


def audit():
    header = SDK.resolve_aliases(SDK.parse_config((WORK / 'build/config/sdkconfig.h').read_text(), True))
    for key, value in SDK.normalized(CHANGES).items():
        SDK.require(header.get(key) == value, 'SDK did not select required setting: ' + key)
    baseline = SDK.resolve_aliases(SDK.parse_config((SOURCE / 'baseline-qio_opi-sdkconfig.h').read_text(), True))
    for key in ('CONFIG_ARDUINO_IDF_COMMIT', 'CONFIG_ARDUINO_IDF_BRANCH'):
        baseline.pop(key, None)
    diff = {key: [baseline.get(key), header.get(key)] for key in baseline.keys() | header.keys()
            if baseline.get(key) != header.get(key)}
    (WORK / 'config-diff.json').write_text(json.dumps(diff, indent=2) + '\n')
    for key, value in DERIVED.items():
        SDK.require(header.get(key) == value, 'Unexpected derived setting: ' + key)
    extra = set(diff) - set(CHANGES) - set(DERIVED)
    SDK.require(not extra, 'Unexpected SDK differences: ' + ', '.join(sorted(extra)))
    return header


def export():
    audit()
    destination = WORK / 'export/esp32s3'
    # Keep frequency-independent, pinned vendor blobs and unchanged SDK headers.
    # Every linked, source-built archive is replaced by this build, not a header edit.
    for relative in ('lib', 'ld', 'include', 'flags', 'qio_opi', 'esp_sr'):
        if (BASE / relative).is_dir():
            shutil.copytree(BASE / relative, destination / relative, dirs_exist_ok=True)
    (destination / 'bin').mkdir(parents=True, exist_ok=True)
    ninja = (WORK / 'build/build.ninja').read_text()
    rows = re.findall(r'^  LINK_LIBRARIES = (.*)$', ninja, re.M)
    SDK.require(len(rows) == 1, 'Expected one SDK application link command')
    archives = []
    for token in rows[0].split():
        if token.endswith('.a'):
            path = Path(token.replace('$:', ':').strip('"'))
            if not path.is_absolute():
                path = WORK / 'build' / path
            path = path.resolve()
            SDK.require(path.is_file(), 'Missing linked archive: ' + str(path))
            if path not in archives:
                archives.append(path)
    by_name = {}
    for path in archives:
        by_name.setdefault(path.name, []).append(path)
    records = {}
    info = json.loads((WORK / 'build/project_description.json').read_text())['build_component_info']
    for file in list((destination / 'lib').glob('*.a')) + list((destination / 'qio_opi').glob('*.a')):
        candidates = by_name.get(file.name, [])
        # Match the pinned upstream exporter's aliases for duplicate basenames.
        alias = re.fullmatch(r'(.+)_([2-9])\.a', file.name)
        if alias:
            candidates = by_name.get(alias[1] + '.a', [])
            index = int(alias[2]) - 1
            candidates = [candidates[index]] if len(candidates) > index else candidates if len(candidates) == 1 else []
        elif len(candidates) > 1:
            candidates = candidates[:1]
        if candidates:
            SDK.require(len(candidates) == 1, 'Ambiguous archive: ' + file.name)
            shutil.copy2(candidates[0], file)
            records[file.relative_to(destination).as_posix()] = {
                'source': str(candidates[0]), 'sha256': SDK.digest(file)}
        else:
            # Unlinked vendor/debug libraries are retained for SDK completeness.
            # Reject an unaccounted source-built component rather than mixing clocks.
            component = file.stem.removeprefix('lib')
            SDK.require(component not in info, 'Unreplaced built component: ' + file.name)
    for required in ('libesp_psram.a', 'libspi_flash.a', 'libesp_system.a', 'libesp_hw_support.a',
                     'libbootloader_support.a', 'libfreertos.a'):
        key = 'qio_opi/' + required
        SDK.require(key in records and SDK.digest(BASE / key) != records[key]['sha256'],
                    'Unrebuilt memory archive: ' + key)
    header = (WORK / 'build/config/sdkconfig.h').read_text()
    header += '\n#define CONFIG_ARDUINO_IDF_COMMIT "2f7dcd862a"\n#define CONFIG_ARDUINO_IDF_BRANCH "release/v5.4"\n'
    (destination / 'qio_opi/include/sdkconfig.h').write_text(header)
    shutil.copy2(WORK / 'sdkconfig', destination / 'sdkconfig')
    shutil.copy2(WORK / 'build/esp-idf/esp_system/ld/sections.ld', destination / 'qio_opi/sections.ld')
    shutil.copy2(WORK / 'build/bootloader/bootloader.elf', destination / 'bin/bootloader_qio_120m.elf')
    (WORK / 'sdk-provenance.json').write_text(json.dumps({
        'experimental': True, 'source_pins': SDK.PROFILE['sources'], 'configuration': CHANGES,
        'archives': records, 'hardware_verified': False}, indent=2) + '\n')
    print('PASS: isolated SDK exported; nothing installed or flashed', flush=True)


def firmware():
    audit()
    provenance = json.loads((WORK / 'sdk-provenance.json').read_text())
    SDK.require(provenance['configuration'] == CHANGES, 'SDK export is stale')
    for relative, record in provenance['archives'].items():
        SDK.require(SDK.digest(WORK / 'export/esp32s3' / relative) == record['sha256'],
                    'SDK archive changed: ' + relative)
    subprocess.run([os.sys.executable, str(ROOT / 'tools/benchmarks/prepare_rgb_120_trial.py'), '--check'],
                   check=True)
    cli = Path(os.environ['ProgramFiles']) / 'Arduino IDE/resources/app/lib/backend/resources/arduino-cli.exe'
    config = Path.home() / 'Documents/Arduino/ofe-high-performance-sdk/arduino-cli.yaml'
    output = ROOT / 'firmware-tests/DisplayRgb120Trial'
    log = WORK / 'firmware-build.log'
    command = [str(cli), 'compile', '--config-file', str(config), '--fqbn',
               'ofe:esp32:ofe800:UploadSpeed=921600', '--jobs', '6',
               '--build-property', 'tools.esp32-arduino-libs.path=' + str(WORK / 'export'),
               '--build-property', 'build.boot_freq=120m',
               '--build-path', str(WORK / 'firmware-build'), '--output-dir', str(output),
               str(ROOT / 'tools/benchmarks/DisplayRgb120Trial')]
    properties = subprocess.check_output(command[:2] + ['--show-properties'] + command[2:], cwd=ROOT, text=True)
    resolved = dict(line.split('=', 1) for line in properties.splitlines() if '=' in line)
    SDK.require(Path(resolved.get('compiler.sdk.path', '')).resolve() == (WORK / 'export/esp32s3').resolve(),
                'Arduino selected the wrong SDK')
    SDK.require(resolved.get('build.boot_freq') == '120m' and resolved.get('build.img_freq') == '80m',
                'Wrong bootloader selection / ROM image frequency')
    print('Building rotated 120 MHz trial; log: ' + str(log), flush=True)
    command.insert(2, '--verbose')
    with log.open('w', encoding='utf-8') as stream:
        result = subprocess.run(command, cwd=ROOT, stdout=stream, stderr=subprocess.STDOUT)
    print('\n'.join(log.read_text(errors='replace').splitlines()[-24:]))
    SDK.require(result.returncode == 0, 'Full firmware build failed')
    binary = output / 'DisplayRgb120Trial.ino.bin'
    image = binary.read_bytes()
    SDK.require(image[0] == 0xE9 and int.from_bytes(image[12:14], 'little') == 9, 'Wrong chip image')
    for token in (b'target=DISPLAY_800X480;', b'RC-Psram120Trial;', b'PSRAM XIP enabled'):
        SDK.require(token in image, 'Missing firmware marker: ' + repr(token))
    SDK.require(len(image) <= 3342336, 'Application exceeds existing OTA partition')
    shutil.copy2(Path.home() / 'Documents/Arduino/ofe-high-performance-sdk/ide-platform/tools/partitions/boot_app0.bin',
                 output / 'boot_app0.bin')
    (output / 'build-verification.json').write_text(json.dumps({
        'experimental': True, 'hardware_verified': False, 'transport': 'USB, matching bootloader required',
        'rotation_degrees': 180, 'render': 'PARTIAL', 'pclk_hz': 16000000,
        'psram_mhz': 120, 'flash_mhz_after_boot': 120, 'rom_image_header': '80m (IDF requirement)',
        'source_pins': SDK.PROFILE['sources'],
        'files': {p.name: SDK.digest(p) for p in output.iterdir() if p.suffix in ('.bin', '.elf')}
    }, indent=2) + '\n')
    print('PASS: rotated 120 MHz S3 trial linked; nothing flashed. SHA256: ' + SDK.digest(binary))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('configure', 'build', 'export', 'firmware'))
    parser.add_argument('--jobs', type=int, choices=range(1, 9), default=4)
    args = parser.parse_args()
    env = prepare()
    if args.action == 'configure':
        run([SOURCE / 'python/Scripts/python.exe', SOURCE / 'builder/esp-idf/tools/idf.py',
             '-B', WORK / 'build', '-DIDF_TARGET=esp32s3', '-DSDKCONFIG=' + (WORK / 'sdkconfig').as_posix(),
             '-DSDKCONFIG_DEFAULTS=' + (WORK / 'sdkconfig.defaults').as_posix(), 'reconfigure'], env)
        audit()
    elif args.action == 'build':
        audit()
        run([shutil.which('cmake.exe', path=env['PATH']), '--build', WORK / 'build',
             '--parallel', args.jobs], env)
    elif args.action == 'export':
        export()
    else:
        firmware()
