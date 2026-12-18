"""Exercise actual local RX/config handlers, without a device or SDK mutation."""
import os
from pathlib import Path
import subprocess
from display_ui_invariants import function

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'tools/tests/build-checks/serial-runtime-native'


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    vc = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk = Path('C:/Program Files (x86)/Windows Kits/10')
    ver = '10.0.26100.0'
    env = dict(os.environ)
    env['INCLUDE'] = ';'.join(str(p) for p in (vc/'include', sdk/f'Include/{ver}/ucrt', sdk/f'Include/{ver}/shared', sdk/f'Include/{ver}/um'))
    env['LIB'] = ';'.join(str(p) for p in (vc/'lib/x64', sdk/f'Lib/{ver}/ucrt/x64', sdk/f'Lib/{ver}/um/x64'))
    for module in ('UniversalRs232Module', 'ModbusRtuModule'):
        source = (ROOT / 'Module' / module / (module + '.ino')).read_text(encoding='utf-8-sig')
        names = ('config_value', 'clean_copy', 'serial_config_from_frame', 'handle_save_config', 'localBusPoll')
        (OUT/'handlers.inc.h').write_text('\n'.join(function(source, name) for name in names), encoding='utf-8')
        exe = OUT / (module + '.exe')
        defines = ['/DUNIVERSAL'] if module == 'UniversalRs232Module' else []
        subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/utf-8', '/W4',
                        '/D_CRT_SECURE_NO_WARNINGS', *defines, '/I' + str(OUT),
                        str(ROOT/'tools/tests/serial_runtime_native.cpp'), '/Fo' + str(OUT) + '/', '/Fe' + str(exe)],
                       env=env, check=True)
        subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    main()
