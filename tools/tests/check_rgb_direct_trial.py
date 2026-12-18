"""Check and optionally build the isolated RGB DIRECT trial; never install or flash."""
import argparse
import hashlib
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'tools/tests/build-checks/rgb-direct-trial'
TRIAL = ROOT / 'tools/benchmarks/DisplayRgbDirectTrial'


def native():
    OUT.mkdir(parents=True, exist_ok=True)
    vc = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk = Path('C:/Program Files (x86)/Windows Kits/10')
    version = '10.0.26100.0'
    env = dict(os.environ)
    env['INCLUDE'] = ';'.join(str(p) for p in (vc / 'include', sdk / f'Include/{version}/ucrt',
                                             sdk / f'Include/{version}/shared', sdk / f'Include/{version}/um'))
    env['LIB'] = ';'.join(str(p) for p in (vc / 'lib/x64', sdk / f'Lib/{version}/ucrt/x64', sdk / f'Lib/{version}/um/x64'))
    exe = OUT / 'swap.exe'
    subprocess.run([str(vc / 'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/utf-8', '/W4', '/O2',
                    str(ROOT / 'tools/tests/rgb_direct_swap_native.cpp'), '/Fo' + str(OUT) + '/', '/Fe' + str(exe)],
                   env=env, check=True)
    subprocess.run([str(exe)], check=True)


def build():
    cli = Path(os.environ['ProgramFiles']) / 'Arduino IDE/resources/app/lib/backend/resources/arduino-cli.exe'
    runtime = Path.home() / 'Documents/Arduino/ofe-high-performance-sdk'
    config = runtime / 'arduino-cli.yaml'
    if not cli.is_file() or not config.is_file():
        raise SystemExit('Existing Arduino CLI / OFE high-performance SDK missing; nothing installed or changed')
    OUT.mkdir(parents=True, exist_ok=True)
    delivery = ROOT / 'firmware-tests/DisplayRgbDirectTrial'
    command = [str(cli), 'compile', '--config-file', str(config), '--fqbn',
               'ofe:esp32:ofe800:UploadSpeed=921600', '--jobs', '2', '--build-path', str(OUT / 'build'),
               '--output-dir', str(delivery), str(TRIAL)]
    log = OUT / 'build.log'
    print('Building isolated DIRECT trial; log: ' + str(log), flush=True)
    with log.open('w', encoding='utf-8') as output:
        result = subprocess.run(command, cwd=ROOT, stdout=output, stderr=subprocess.STDOUT)
    if result.returncode:
        print('\n'.join(log.read_text(encoding='utf-8', errors='replace').splitlines()[-60:]))
        raise SystemExit(result.returncode)
    binary = delivery / 'DisplayRgbDirectTrial.ino.bin'
    data = binary.read_bytes()
    for required in (b'target=DISPLAY_800X480;', b'RC-DirectTrial;', b'LVGL DIRECT TRIAL:',
                     b'RGB diagnostic: PSRAM XIP enabled'):
        if required not in data:
            raise SystemExit('Wrong test firmware: missing ' + repr(required))
    print('PASS: complete high-performance RGB DIRECT trial linked; nothing flashed')
    print('Binary: ' + str(binary))
    print('Bytes: ' + str(len(data)) + ' SHA256: ' + hashlib.sha256(data).hexdigest())
    print('\n'.join(log.read_text(encoding='utf-8', errors='replace').splitlines()[-18:]))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', action='store_true')
    args = parser.parse_args()
    subprocess.run([sys.executable, str(ROOT / 'tools/benchmarks/prepare_rgb_direct_trial.py'), '--check'], check=True)
    build() if args.build else native()
