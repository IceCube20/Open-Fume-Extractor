"""Compile actual display event responses plus reviewed installed NeoPixel path."""
import os
from pathlib import Path
import subprocess
import sys
from display_ui_invariants import function

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'tools/tests/build-checks/display-mailbox-native'
sys.path.insert(0,str(ROOT/'tools/dependencies'))
from neopixel_mutex import load, corrected, idf5_code, BEFORE, AFTER


def main():
    OUT.mkdir(parents=True,exist_ok=True)
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk=Path('C:/Program Files (x86)/Windows Kits/10');ver='10.0.26100.0'
    env=dict(os.environ)
    env['INCLUDE']=';'.join(str(p) for p in (vc/'include',sdk/f'Include/{ver}/ucrt',sdk/f'Include/{ver}/shared',sdk/f'Include/{ver}/um'))
    env['LIB']=';'.join(str(p) for p in (vc/'lib/x64',sdk/f'Lib/{ver}/ucrt/x64',sdk/f'Lib/{ver}/um/x64'))
    def run(source,label,extra=()):
        exe=OUT/(label+'.exe')
        subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/EHsc','/std:c++17','/utf-8','/W3',
            '/I'+str(OUT),*extra,str(ROOT/'tools/tests'/source),'/Fo'+str(OUT)+'/', '/Fe'+str(exe)],env=env,check=True)
        subprocess.run([str(exe)],check=True)
    for name in ('DisplayModule_320x480','DisplayModule_ST7796_320x480','DisplayModule_800x480','DisplayModule_P4_800x480'):
        module=ROOT/'Module'/name
        source=(module/(name+'.ino')).read_text(encoding='utf-8')
        assert 'pending_display_event' not in source
        assert source.count('display_events.take()')==2
        replies=('send_status_response','send_display_settings_response','handle_display_event')
        (OUT/'display_event.inc.h').write_text('\n\n'.join(function(source,symbol) for symbol in replies),encoding='utf-8')
        header=(module/'src/OfeDisplayEventMailbox.h').read_text(encoding='utf-8')
        assert 'static_assert(ATOMIC_INT_LOCK_FREE' not in header
        assert header.count('portENTER_CRITICAL(&mux_)')==header.count('portEXIT_CRITICAL(&mux_)')==3
        run('display_mailbox_native.cpp',name,('/I'+str(module/'src'),'/I'+str(ROOT/'tools/tests/display_mailbox_stubs')))
    library=Path.home()/'Documents/Arduino/libraries/Adafruit_NeoPixel'
    source=load(library)
    fixed=corrected(source)
    assert corrected(fixed)==fixed
    baseline=fixed.replace(AFTER,BEFORE,1)
    for label,code,expect in (('neopixel-before',baseline,0),('neopixel-after',fixed,1)):
        (OUT/'neopixel.inc.h').write_text(idf5_code(code),encoding='utf-8')
        run('neopixel_mutex_native.cpp',label,('/DEXPECT_FIXED='+str(expect),))


if __name__=='__main__':
    main()
