"""Run the actual modullist handlers for all four displays on malformed pages."""
import os
from pathlib import Path
import subprocess
from check_module_ota_native import block
from display_ui_invariants import function

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'tools/tests/build-checks/display-list-native'
NAMES = ('DisplayModule_320x480', 'DisplayModule_ST7796_320x480', 'DisplayModule_800x480', 'DisplayModule_P4_800x480')


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    vc = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk = Path('C:/Program Files (x86)/Windows Kits/10')
    ver = '10.0.26100.0'
    env = dict(os.environ)
    env['INCLUDE'] = ';'.join(str(p) for p in (vc/'include', sdk/f'Include/{ver}/ucrt', sdk/f'Include/{ver}/shared', sdk/f'Include/{ver}/um'))
    env['LIB'] = ';'.join(str(p) for p in (vc/'lib/x64', sdk/f'Lib/{ver}/ucrt/x64', sdk/f'Lib/{ver}/um/x64'))
    for name in NAMES:
        source = (ROOT / 'Module' / name / (name + '.ino')).read_text(encoding='utf-8-sig')
        (OUT/'summary.inc.h').write_text(block(source, r'^struct DisplayModuleSummary \{') + ';\n', encoding='utf-8')
        (OUT/'handlers.inc.h').write_text('\n'.join(function(source, symbol) for symbol in
            ('valid_display_module_list', 'handle_display_module_list')), encoding='utf-8')
        exe = OUT / (name + '.exe')
        subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/utf-8', '/W4',
                        '/D_CRT_SECURE_NO_WARNINGS', '/I' + str(OUT),
                        str(ROOT/'tools/tests/display_list_native.cpp'), '/Fo' + str(OUT) + '/', '/Fe' + str(exe)],
                       env=env, check=True)
        subprocess.run([str(exe)], check=True)
        print('PASS: ' + name, flush=True)


if __name__ == '__main__':
    main()
