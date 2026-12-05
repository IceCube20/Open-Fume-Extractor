"""Compile the actual reset classifier/JSON helper for every MCU source tree."""
import json
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[3]
HERE = Path(__file__).resolve().parent
OUT = ROOT/'tools/tests/build-checks/reset-reason-native'
VC = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
SDK = Path('C:/Program Files (x86)/Windows Kits/10')


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ)
    env['INCLUDE'] = ';'.join(map(str, (VC/'include', SDK/'Include/10.0.26100.0/ucrt', SDK/'Include/10.0.26100.0/shared', SDK/'Include/10.0.26100.0/um')))
    env['LIB'] = ';'.join(map(str, (VC/'lib/x64', SDK/'Lib/10.0.26100.0/ucrt/x64', SDK/'Lib/10.0.26100.0/um/x64')))
    headers = []
    for name in ('OpenFumeExtractorMCU_S3', 'OpenFumeExtractorMCU_P4', 'OpenFumeExtractorMCU_P4_POE'):
        src = ROOT/'OpenFumeExtractorMaster'/name/'src'
        headers.append((src/'MasterResetReason.h').read_bytes())
        exe = OUT/(name+'.exe')
        subprocess.run([str(VC/'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/W4', '/O2',
                        '/I'+str(HERE/'stubs'), '/I'+str(src), str(HERE/'test.cpp'),
                        '/Fo'+str(OUT/(name+'.obj')), '/Fe'+str(exe)], env=env, check=True)
        result = subprocess.run([str(exe)], capture_output=True, text=True, check=True)
        messages = [json.loads(line) for line in result.stdout.splitlines()]
        assert len(messages) == 1600
        for code in range(16):
            assert all(m == messages[code*100] and m['reset_reason'] == code for m in messages[code*100:(code+1)*100])
        print('PASS: '+name+' all reset causes, JSON, repeated reads and unknown fallback')
    assert headers[0] == headers[1] == headers[2]


if __name__ == '__main__':
    main()
