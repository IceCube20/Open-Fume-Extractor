"""Check current MCU main units with actual pinned P4 SDK compiler commands; no linking/flashing."""
import json
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
DATABASE = ROOT / 'tools/tests/build-checks/https-2160-poe/compile_commands.json'


def main():
    entries = json.loads(DATABASE.read_text())
    entry = next(row for row in entries if row['file'].endswith('.ino.cpp'))
    for poe, https in ((True, False), (True, True), (False, False)):
        name = 'OpenFumeExtractorMCU_P4_POE' if poe else 'OpenFumeExtractorMCU_P4'
        sketch = ROOT / 'OpenFumeExtractorMaster' / name
        arguments = [entry['arguments'][0], '-fsyntax-only', '-x', 'c++',
                     '-I' + str(sketch), '-I' + str(sketch / 'src'),
                     '-I' + str(Path.home() / 'Documents/Arduino/libraries/NimBLE-Arduino/src'),
                     '-DOFE_WEB_HTTPS_ENABLE=' + str(int(https))]
        skip = False
        for arg in entry['arguments'][1:]:
            if skip:
                skip = False
                continue
            if arg == '-o':
                skip = True
                continue
            if (arg in ('-c', '-MMD', entry['file']) or
                    arg.startswith('-DOFE_WEB_HTTPS_ENABLE=') or
                    arg.startswith('@') and Path(arg[1:]).name in ('build_opt.h', 'file_opts')):
                continue
            if not poe:
                if arg == '-DOFE_MASTER_P4_WAVESHARE_POE=1':
                    continue
                arg = arg.replace('esp32p4-libs', 'esp32p4_es-libs').replace('-DF_CPU=400000000L', '-DF_CPU=360000000L')
            arguments.append(arg)
        unit = sketch / 'src/MasterScheduler.cpp' if '--scheduler' in sys.argv else sketch / (name + '.ino')
        arguments += ['@' + str(sketch / 'build_opt.h'), str(unit)]
        subprocess.run(arguments, cwd=ROOT, check=True)
        print('PASS: actual P4 compiler / current ' + name + (' HTTPS' if https else ' HTTP') + ' / ' + unit.name, flush=True)


if __name__ == '__main__':
    main()
