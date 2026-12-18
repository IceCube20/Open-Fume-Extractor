"""MSVC fault injection against all four canonical displays' production functions.

The controls builder is extracted unchanged through lv_obj_clean: construction
after deletion is irrelevant to the editor lifetime test. No policy is modeled.
"""
import os
from pathlib import Path
import subprocess

from display_ui_invariants import function

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'tools/tests/build-checks/display-reliability-native'
NAMES = ('DisplayModule_320x480', 'DisplayModule_ST7796_320x480',
         'DisplayModule_800x480', 'DisplayModule_P4_800x480')


def main():
    vc = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk = Path('C:/Program Files (x86)/Windows Kits/10')
    ver = '10.0.26100.0'
    env = dict(os.environ)
    env['INCLUDE'] = ';'.join(str(p) for p in
                            (vc/'include', sdk/f'Include/{ver}/ucrt',
                             sdk/f'Include/{ver}/shared', sdk/f'Include/{ver}/um'))
    env['LIB'] = ';'.join(str(p) for p in
                        (vc/'lib/x64', sdk/f'Lib/{ver}/ucrt/x64', sdk/f'Lib/{ver}/um/x64'))
    for name in NAMES:
        out = OUT / name
        out.mkdir(parents=True, exist_ok=True)
        folder = ROOT / 'Module' / name
        source = (folder / (name + '.ino')).read_text(encoding='utf-8-sig')
        symbols = ['alloc_cache', 'init_psram_caches', 'handle_display_module_detail',
                   'lv_numeric_hide', 'lv_numeric_keyboard_event']
        rgb = '800x480' in name
        if rgb:
            symbols += ['fw_update_buffer_reset', 'fw_update_buffer_flush',
                        'fw_update_buffer_append', 'handle_fw_begin']
        generated = '\n\n'.join(function(source, symbol) for symbol in symbols)
        controls = (folder / 'src/OfeDisplayControlsUi.inc.h').read_text()
        deletion = '  lv_obj_clean(ui_detail_controls);'
        prefix = controls[controls.index('static void lv_build_detail_controls()'):]
        prefix = prefix[:prefix.index(deletion) + len(deletion)] + '\n}\n'
        (out / 'production.inc.h').write_text(generated + '\n' + prefix, encoding='utf-8')
        # Retain P4's real image guard; missing staging must reject before it advances.
        flags = ['/DRGB=1'] if rgb else []
        if 'P4_' in name:
            flags += ['/DP4=1']
        exe = out / 'reliability.exe'
        subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc',
                        '/std:c++17', '/utf-8', '/W4', *flags,
                        '/I'+str(out), '/I'+str(folder/'src'), '/I'+str(ROOT/'tools/tests/usb_state_wait_stubs'),
                        str(ROOT/'tools/tests/display_reliability_native.cpp'),
                        '/Fo'+str(out)+'/', '/Fe'+str(exe)], env=env, check=True)
        subprocess.run([str(exe)], check=True)
        print('PASS: ' + name, flush=True)


if __name__ == '__main__':
    main()
