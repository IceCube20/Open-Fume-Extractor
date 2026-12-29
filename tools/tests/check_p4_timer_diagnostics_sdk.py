"""Syntax-check the new diagnostic translation unit against existing P4 SDK flags.

No object, link, firmware build, Arduino cache edit or upload is performed.
"""
import argparse
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--commands', type=Path, default=ROOT/'tools/tests/build-checks/display-board-syntax/DisplayModule_P4_800x480/compile_commands.json')
    args = parser.parse_args()
    entry = json.loads(args.commands.read_text(encoding='utf-8-sig'))[0]
    source = ROOT/'Module/DisplayModule_P4_800x480/src/OfeP4TimerDiagnostics.cpp'
    command = [entry['arguments'][0], '-fsyntax-only']
    skip = False
    for argument in entry['arguments'][1:]:
        if skip:
            skip = False
        elif argument == '-o':
            skip = True
        elif argument not in ('-c', '-MMD', entry['file']):
            command.append(argument)
    for enabled in (1, 0):
        subprocess.run(command + [f'-DOFE_P4_TIMER_DIAGNOSTICS={enabled}', str(source)], cwd=ROOT, check=True, timeout=120)
    print('PASS: diagnostic .cpp, enabled and disabled, installed P4 SDK flags (syntax only)')


if __name__ == '__main__':
    main()
