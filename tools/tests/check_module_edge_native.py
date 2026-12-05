"""Run extracted Universal/Modbus/FanIO Pro edge paths with SDK substitutes."""
import os
from pathlib import Path
import subprocess
from display_ui_invariants import function

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'tools/tests/build-checks/module-edge-native'


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    groups = {
        'universal': ('UniversalRs232Module', ('str_eq_ci', 'hex_nibble',
            'binary_is_sep', 'binary_append_value', 'parse_hex_sequence', 'binary_build_template')),
        'modbus': ('ModbusRtuModule', ('append_active_checksum', 'local_send_raw',
            'local_send_line', 'handle_entity_set', 'modbus_send_request')),
        'pressure': ('FanIoProModule', ('pressure_sensor_begin', 'configure_dynamic_hardware')),
    }
    for label, (module, names) in groups.items():
        source = (ROOT / f'Module/{module}/{module}.ino').read_text(encoding='utf-8')
        (OUT / f'{label}.inc.h').write_text('\n'.join(function(source, name) for name in names), encoding='utf-8')
    vc = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk = Path('C:/Program Files (x86)/Windows Kits/10')
    ver = '10.0.26100.0'
    env = dict(os.environ)
    env['INCLUDE'] = ';'.join(str(p) for p in (vc/'include', sdk/f'Include/{ver}/ucrt',
        sdk/f'Include/{ver}/shared', sdk/f'Include/{ver}/um'))
    env['LIB'] = ';'.join(str(p) for p in (vc/'lib/x64', sdk/f'Lib/{ver}/ucrt/x64', sdk/f'Lib/{ver}/um/x64'))
    exe = OUT / 'test.exe'
    subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/utf-8', '/W4',
        '/I'+str(OUT), str(ROOT/'tools/tests/module_edge_native.cpp'),
        '/Fo'+str(OUT)+'/', '/Fe'+str(exe)], env=env, check=True)
    subprocess.run([str(exe)], check=True)
    subprocess.run([os.sys.executable, str(ROOT/'tools/tests/display_hybrid_native/extract_refactor.py'),
        str(OUT/'generated_refactor.inc.h')], check=True)
    regression = OUT / 'refactor.exe'
    subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/utf-8', '/W3',
        '/I'+str(OUT), str(ROOT/'tools/tests/display_hybrid_native/test_refactor.cpp'),
        '/Fo'+str(OUT)+'/', '/Fe'+str(regression)], env=env, check=True)
    subprocess.run([str(regression)], check=True)


if __name__ == '__main__':
    main()
