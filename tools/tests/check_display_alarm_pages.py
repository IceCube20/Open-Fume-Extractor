"""Exercise production MCU alarm sender and all four display parsers/list renderers."""
import os
import re
import subprocess
import sys
from pathlib import Path
from display_ui_invariants import function

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / 'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'
OUT = ROOT / 'tools/tests/build-checks/display-alarm-pages'
NAMES = ('DisplayModule_320x480', 'DisplayModule_ST7796_320x480',
         'DisplayModule_800x480', 'DisplayModule_P4_800x480')


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    subprocess.run([sys.executable, str(ROOT / 'tools/tests/mcu_capacity_native/extract.py')], check=True)
    master = (SRC / 'MasterScheduler.cpp').read_text(encoding='utf-8-sig')
    assert master.count('rec->display_alarm_page_start = rec->display_async_alarm_next = 0;') == 2
    functions = [re.search(r'^(?:bool|void) MasterScheduler::' + name + r'\(.*?^}\n', master, re.M | re.S).group()
                 for name in ('sendDisplayAlarms', 'completeDisplayCacheResponse')]
    (OUT / 'sender.inc').write_text('\n'.join(functions), encoding='utf-8')
    bus = (SRC / 'bus/Rs485PeripheralBus.cpp').read_text(encoding='utf-8-sig')
    helpers = [re.search(r'^(?:void|uint16_t) ' + name + r'\(.*?^}\n', bus, re.M | re.S).group()
               for name in ('put_u16_le', 'put_u32_le', 'get_u16_le')]
    (OUT / 'wire.inc').write_text('namespace jbc_rs485 {\n' + '\n'.join(helpers) + '\n}', encoding='utf-8')
    for name in NAMES:
        folder = ROOT / 'Module' / name
        source = (folder / (name + '.ino')).read_text(encoding='utf-8-sig')
        (OUT / 'receiver.inc').write_text('\n'.join(function(source, symbol) for symbol in
            ('lv_alarm_add', 'apply_display_alarm_payload', 'handle_display_alarms',
             'screensaver_alarm_hidden', 'screensaver_first_alarm_index',
             'screensaver_alarm_count', 'screensaver_alarm_is_critical',
             'screensaver_alarm_title', 'screensaver_alarm_detail')), encoding='utf-8')
        for header in ('OfeDisplayAlarmPages.h', 'OfeDisplayAlarmListUi.inc.h'):
            assert (folder / 'src' / header).read_bytes() == (ROOT / 'Module' / NAMES[0] / 'src' / header).read_bytes()
        assert 'master_alarm_pages.available != last_drawn_status.master_alarm_pages.available' in source
        assert 'lv_alarm_scroll_event, LV_EVENT_SCROLL' in source
        vc = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
        sdk = Path('C:/Program Files (x86)/Windows Kits/10'); version = '10.0.26100.0'
        env = dict(os.environ)
        env['INCLUDE'] = ';'.join(str(p) for p in (vc/'include', sdk/f'Include/{version}/ucrt', sdk/f'Include/{version}/shared', sdk/f'Include/{version}/um'))
        env['LIB'] = ';'.join(str(p) for p in (vc/'lib/x64', sdk/f'Lib/{version}/ucrt/x64', sdk/f'Lib/{version}/um/x64'))
        for variant, defines in (('s3', []), ('p4', ['/DCONFIG_IDF_TARGET_ESP32P4=1'])):
            binary = OUT / (name + '-' + variant + '.exe')
            subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/utf-8', '/W3', '/O2',
                '/D_CRT_SECURE_NO_WARNINGS', *defines, '/I'+str(SRC), '/I'+str(folder/'src'), '/I'+str(OUT),
                '/I'+str(ROOT/'tools/tests/build-checks/mcu-capacity-native'), '/I'+str(ROOT/'tools/tests/mcu_capacity_native/stubs'),
                str(ROOT/'tools/tests/display_alarm_pages_native.cpp'), str(SRC/'ModuleRegistry.cpp'),
                '/Fo'+str(OUT)+'/', '/Fe'+str(binary)], env=env, check=True)
            subprocess.run([str(binary)], check=True)
            print('PASS:', name, variant, flush=True)


if __name__ == '__main__':
    main()
