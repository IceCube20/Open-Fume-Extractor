"""Syntax-check audio against installed release SDKs, without building/flashing firmware."""
import argparse
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--profile', default='OpenFumeExtractorMCU_P4_POE')
    args = parser.parse_args()
    profile = args.profile
    database = ROOT / 'tools/tests/build-checks/community-release' / profile / 'compile_commands.json'
    entries = json.loads(database.read_text())
    sketch = ROOT / 'OpenFumeExtractorMaster' / profile
    for relative, suffix in [('src/MasterAudioService.cpp', 'MasterSdStorage.cpp'),
                             ('src/MasterAudioClips.cpp', 'MasterSdStorage.cpp'),
                             ('src/audio/Es8311Driver.c', '.c'),
                             ('src/MasterSettingsStore.cpp', 'MasterSdStorage.cpp'),
                             (profile + '.ino', '.ino.cpp')]:
        entry = next(e for e in entries if e['file'].endswith(suffix))
        original = entry['arguments']
        command = []
        skip = False
        for arg in original:
            if skip:
                skip = False
                continue
            if arg in ('-o', '-MF', '-MT', '-MQ'):
                skip = True
                continue
            if arg in ('-MMD', '-MD', '-MP', '-c') or arg == entry['file']:
                continue
            command.append(arg)
        command += ['-fsyntax-only', '-I' + str(sketch)]
        if relative.endswith('.ino'):
            command += ['-x', 'c++']
        command += [str(sketch / relative)]
        subprocess.run(command, cwd=entry['directory'], check=True)
        print('PASS:', profile, relative, flush=True)


if __name__ == '__main__':
    main()
