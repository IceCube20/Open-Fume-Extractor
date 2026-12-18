"""Syntax-only check current MCU UI/command paths and scheduler using release SDK flags."""
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def main():
    for profile in ('OpenFumeExtractorMCU_S3', 'OpenFumeExtractorMCU_P4', 'OpenFumeExtractorMCU_P4_POE'):
        build = ROOT/'tools/tests/build-checks/community-release'/profile
        entries = json.loads((build/'compile_commands.json').read_text())
        sketch = ROOT/'OpenFumeExtractorMaster'/profile
        for relative, suffix in ((profile+'.ino', '.ino.cpp'), ('src/MasterScheduler.cpp', 'MasterScheduler.cpp')):
            entry = next(item for item in entries if item['file'].endswith(suffix))
            original = entry['arguments']
            command = [original[0], '-fsyntax-only', '-I'+str(sketch), '-I'+str(sketch/'src')]
            skip = False
            for arg in original[1:]:
                if skip:
                    skip = False
                    continue
                if arg in ('-o', '-MF', '-MT', '-MQ'):
                    skip = True
                    continue
                if arg in ('-MMD', '-MD', '-MP', '-c') or arg == entry['file']:
                    continue
                command.append(arg)
            if relative.endswith('.ino'):
                command += ['-x', 'c++']
            command.append(str(sketch/relative))
            subprocess.run(command, cwd=entry['directory'], check=True, timeout=180)
            print('PASS: SDK syntax', profile, relative, flush=True)


if __name__ == '__main__':
    main()
