"""Run production orientation state/runtime helpers, without firmware builds or uploads."""
import os
from pathlib import Path
import subprocess
from check_module_ota_native import block

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'tools/tests/build-checks/display-orientation-native'


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    vc = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk = Path('C:/Program Files (x86)/Windows Kits/10')
    version = '10.0.26100.0'
    env = dict(os.environ)
    env['INCLUDE'] = ';'.join(str(p) for p in (vc/'include', sdk/f'Include/{version}/ucrt', sdk/f'Include/{version}/shared', sdk/f'Include/{version}/um'))
    env['LIB'] = ';'.join(str(p) for p in (vc/'lib/x64', sdk/f'Lib/{version}/ucrt/x64', sdk/f'Lib/{version}/um/x64'))
    for board in ('DisplayModule_320x480', 'DisplayModule_ST7796_320x480', 'DisplayModule_800x480', 'DisplayModule_P4_800x480'):
        exe = OUT / (board + '.exe')
        flags = ['/DOFE_DISPLAY_ORIENTATION_RGB=1'] if '800x480' in board else (
            ['/DOFE_ST7796_DMA_PATH=1'] if 'ST7796' in board else ['/DDISPLAY_QSPI_ASYNC_FULL_FRAME=1'])
        subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/utf-8', '/W4', '/O2',
                        *flags, '/I'+str(ROOT/'Module'/board/'src'), str(ROOT/'tools/tests/display_orientation_native.cpp'),
                        '/Fo'+str(OUT)+'/', '/Fe'+str(exe)], env=env, check=True)
        subprocess.run([str(exe)], check=True, timeout=30)
    methods = []
    for profile in ('OpenFumeExtractorMCU_S3', 'OpenFumeExtractorMCU_P4', 'OpenFumeExtractorMCU_P4_POE'):
        source = (ROOT/'OpenFumeExtractorMaster'/profile/'src/MasterScheduler.cpp').read_text(encoding='utf-8-sig')
        methods.append(block(source, r'^bool MasterScheduler::setDisplaySettings\('))
    assert len(set(methods)) == 1, 'MCU settings implementations diverged'
    (OUT/'display_settings.inc.h').write_text(methods[0], encoding='utf-8')
    exe = OUT/'display-settings.exe'
    subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/utf-8', '/W4', '/O2',
                    '/I'+str(OUT), str(ROOT/'tools/tests/display_orientation_settings_native.cpp'),
                    '/Fo'+str(OUT)+'/', '/Fe'+str(exe)], env=env, check=True)
    subprocess.run([str(exe)], check=True, timeout=30)
    lvgl = Path(os.environ['USERPROFILE'])/'Documents/Arduino/libraries/lvgl/src/core/lv_refr.c'
    source = lvgl.read_text(encoding='utf-8-sig')
    sync = block(source, r'^static void refr_sync_areas\(void\)\s*\{')
    (OUT/'lvgl_refr_sync_areas.inc.h').write_text(sync, encoding='utf-8')
    exe = OUT/'lvgl-orientation-sync.exe'
    subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/utf-8', '/W4', '/O2',
                    '/I'+str(OUT), str(ROOT/'tools/tests/display_orientation_lvgl_sync_native.cpp'),
                    '/Fo'+str(OUT)+'/', '/Fe'+str(exe)], env=env, check=True)
    subprocess.run([str(exe)], check=True, timeout=30)


if __name__ == '__main__':
    main()
