"""Exercise display remote sessions/capture; no firmware compilation or upload."""
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'tools/tests/build-checks/display-cli-remote-native'
BOARDS = ('DisplayModule_320x480', 'DisplayModule_ST7796_320x480',
          'DisplayModule_800x480', 'DisplayModule_P4_800x480')


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    vc = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk = Path('C:/Program Files (x86)/Windows Kits/10')
    version = '10.0.26100.0'
    env = dict(os.environ)
    env['INCLUDE'] = ';'.join(str(p) for p in (vc/'include', sdk/f'Include/{version}/ucrt',
                                               sdk/f'Include/{version}/shared', sdk/f'Include/{version}/um'))
    env['LIB'] = ';'.join(str(p) for p in (vc/'lib/x64', sdk/f'Lib/{version}/ucrt/x64', sdk/f'Lib/{version}/um/x64'))
    for board in BOARDS:
        for test in ('display_cli_remote_native', 'display_cli_bridge_native'):
            exe = OUT / (board + '-' + test + '.exe')
            subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/W4', '/O2',
                            '/I'+str(ROOT/'Module'/board/'src'), str(ROOT/'tools/tests'/ (test+'.cpp')),
                            '/Fo'+str(OUT)+'/', '/Fe'+str(exe)], env=env, check=True)
            subprocess.run([str(exe)], check=True, timeout=30)


if __name__ == '__main__':
    main()
