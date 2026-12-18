"""Check current module sketches with their real installed Arduino compiler flags.

Only test inputs are written; cached firmware, libraries and devices are untouched.
This compiles syntax, not a full application link or a flashable release image.
"""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
from check_display_board_syntax import ROOT, current_source

NAMES = ('FanIoModule', 'FanIoProModule', 'JbcBusModule', 'JbcUsbModule',
         'WellerZeroSmogModule', 'UniversalRs232Module', 'ModbusRtuModule')


def normalized(value):
    return re.sub(r'\\+', '/', str(value)).rstrip('/').lower()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cache-root', type=Path, default=Path(os.environ['LOCALAPPDATA'])/'arduino/sketches')
    args = parser.parse_args()
    candidates = []
    for path in args.cache_root.glob('*/build.options.json'):
        options = json.loads(path.read_text(encoding='utf-8-sig'))
        candidates.append((path.parent, normalized(options.get('sketchLocation', ''))))
    for name in NAMES:
        folder = ROOT/'Module'/name
        caches = [p for p, location in candidates if location == normalized(folder)]
        if len(caches) != 1:
            raise RuntimeError(f'Need exactly one matching Arduino build cache for {name}: {caches}')
        cache = caches[0]
        database = json.loads((cache/'compile_commands.json').read_text(encoding='utf-8-sig'))
        entry = next(item for item in database if Path(item['file']).name == name + '.ino.cpp')
        build = ROOT/'tools/tests/build-checks/module-board-syntax'/name
        build.mkdir(parents=True, exist_ok=True)
        source = build/(name + '.cpp')
        source.write_text(current_source(folder, name, cache), encoding='utf-8')
        command = [entry['arguments'][0], '-fsyntax-only', '-I' + str(folder), '-I' + str(folder/'src')]
        if not Path(command[0]).exists() and Path(command[0] + '.exe').exists():
            command[0] += '.exe'
        skip = False
        for argument in entry['arguments'][1:]:
            if skip:
                skip = False
            elif argument == '-o':
                skip = True
            elif argument not in ('-c', '-MMD', entry['file']):
                command.append(argument)
        command.append(str(source))
        (build/'compile_commands.json').write_text(json.dumps([{
            'arguments': command, 'file': str(source), 'directory': str(ROOT),
        }], indent=2), encoding='utf-8')
        subprocess.run(command, cwd=ROOT, timeout=180, check=True)
        print('PASS: current ' + name + ', installed board/SDK flags and project headers', flush=True)


if __name__ == '__main__':
    main()
