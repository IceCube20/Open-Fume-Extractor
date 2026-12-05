"""Native tests of real JBC USB state-lock handoff and bus dispatcher."""
import os
from pathlib import Path
import subprocess
from display_ui_invariants import function

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'tools/tests/build-checks/usb-state-wait-native'


def main():
    OUT.mkdir(parents=True,exist_ok=True)
    source=(ROOT/'Module/JbcUsbModule/JbcUsbModule.ino').read_text(encoding='utf-8')
    (OUT/'usb_dispatch.inc.h').write_text(function(source,'handle_rs485'),encoding='utf-8')
    loop=source[source.index('\nvoid loop()'):]
    for name in ('poll_usb_transport','poll_jbc_rx','poll_jbc_protocol'):
        assert f'if (!fw_update_active && !Update.isRunning() && !rs485_worker.ioBusy()) {name}();' in loop
    wait=function(source,'usb_wait_sync_transfer')
    assert wait.index('IoPause pause')<wait.index('slot->wait(timeout_ms)')<wait.index('if (completed)')
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk=Path('C:/Program Files (x86)/Windows Kits/10');ver='10.0.26100.0'
    env=dict(os.environ)
    env['INCLUDE']=';'.join(str(p) for p in (vc/'include',sdk/f'Include/{ver}/ucrt',sdk/f'Include/{ver}/shared',sdk/f'Include/{ver}/um'))
    env['LIB']=';'.join(str(p) for p in (vc/'lib/x64',sdk/f'Lib/{ver}/ucrt/x64',sdk/f'Lib/{ver}/um/x64'))
    exe=OUT/'test.exe'
    subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/EHsc','/std:c++17','/utf-8','/W4',
        '/I'+str(OUT),'/I'+str(ROOT/'tools/tests/usb_state_wait_stubs'),
        '/I'+str(ROOT/'Module/JbcUsbModule/src'),str(ROOT/'tools/tests/usb_state_wait_native.cpp'),
        '/Fo'+str(OUT)+'/', '/Fe'+str(exe)],env=env,check=True)
    subprocess.run([str(exe)],check=True)


if __name__=='__main__':
    main()
