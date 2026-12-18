"""Check the event wrapper with actual target headers/ABI before linking."""
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]
CACHE = ROOT / 'tools/tests/build-checks/p4-timing-trial/build'
TRIAL = ROOT / 'tools/benchmarks/DisplayP4TimingTrial'

entries = json.loads((CACHE / 'compile_commands.json').read_text())
entry = next(item for item in entries if Path(item['file']).name == 'P4DrawTiming.cpp')
command = [entry['arguments'][0], '-fsyntax-only', '-I' + str(TRIAL / 'src'), '-I' + str(TRIAL)]
skip = False
for argument in entry['arguments'][1:]:
    if skip:
        skip = False
    elif argument in ('-o', '-MF'):
        skip = True
    elif argument.startswith('@') and Path(argument[1:].strip('"')).name == 'build_opt.h':
        command.append('@' + str(TRIAL / 'build_opt.h'))
    elif argument not in ('-c', '-MMD', entry['file']):
        command.append(argument)
subprocess.run(command + [str(TRIAL / 'src/P4DrawTiming.cpp')], check=True, cwd=ROOT, timeout=180)
print('PASS: event fast path with actual P4 LVGL types, FreeRTOS ownership and target compiler', flush=True)
