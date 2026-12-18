"""Compile the experimental frame handoff against cached, real S3 SDK flags."""
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]
database = ROOT / 'tools/tests/build-checks/rgb-direct-trial/build/compile_commands.json'
entry = next(e for e in json.loads(database.read_text(encoding='utf-8-sig'))
             if e['file'].endswith('.ino.cpp'))
source = ROOT / 'tools/tests/display_hybrid_native/page_flip_board.cpp'
arguments = [entry['arguments'][0], '-fsyntax-only']
skip = False
for argument in entry['arguments'][1:]:
    if skip:
        skip = False
    elif argument == '-o':
        skip = True
    elif argument not in ('-c', '-MMD'):
        arguments.append(str(source) if argument == entry['file'] else argument)
if not Path(arguments[0]).exists():
    arguments[0] += '.exe'
for mode in (0, 1, 2, 3):
    subprocess.run(arguments + ['-DOFE_RGB_DEFERRED_SYNC=' + str(int(mode > 0)),
                               '-DOFE_RGB_SCHEDULED_SYNC=' + str(int(mode >= 2)),
                               '-DOFE_RGB_PIPELINED_SYNC=' + str(int(mode == 3))],
                   cwd=entry['directory'], check=True, timeout=180)
    print('PASS: frame handoff helper mode ' + str(mode) + ' with actual ESP32-S3 SDK/compiler and RGB callback ABI', flush=True)
