"""Compile actual display detail exchange and production navigation prefix."""
import os
from pathlib import Path
import subprocess
from display_ui_invariants import function

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'tools/tests/build-checks/display-detail-exchange-native'


def main():
    OUT.mkdir(parents=True,exist_ok=True)
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk=Path('C:/Program Files (x86)/Windows Kits/10');ver='10.0.26100.0'
    env=dict(os.environ)
    env['INCLUDE']=';'.join(str(p) for p in (vc/'include',sdk/f'Include/{ver}/ucrt',sdk/f'Include/{ver}/shared',sdk/f'Include/{ver}/um'))
    env['LIB']=';'.join(str(p) for p in (vc/'lib/x64',sdk/f'Lib/{ver}/ucrt/x64',sdk/f'Lib/{ver}/um/x64'))
    headers=[]
    for name in ('DisplayModule_320x480','DisplayModule_ST7796_320x480','DisplayModule_800x480','DisplayModule_P4_800x480'):
        folder=ROOT/'Module'/name
        source=(folder/(name+'.ino')).read_text(encoding='utf-8')
        headers.append((folder/'src/OfeDisplayDetailExchange.h').read_bytes())
        assert '#define selected_module (*detail_exchange.selected())' in source
        init=function(source,'init_psram_caches')
        assert 'alloc_cache(sizeof(DisplayModuleDetail), 2,' in init
        assert 'detail_exchange.begin(selected_module_psram)' in init
        handle=function(source,'handle_frame')
        assert handle.index('TransportGuard')<handle.index('display_wifi.handleConfig(req)')
        for command in ('CMD_DISPLAY_STATUS','CMD_DISPLAY_UPDATE','CMD_DISPLAY_MODULE_DETAIL','CMD_DISPLAY_DETAIL_PAGE'):
            assert command in handle[:handle.index('display_wifi.handleConfig(req)')]
        assert function(source,'apply_display_module_detail').count('detail_exchange.accepts(m.addr)')==1
        assert function(source,'parse_display_extension').count('detail_exchange.accepts(m.addr)')==1
        ui=function(source,'process_display_ui_once')
        assert ui.index('detail_exchange.tryPull()')<ui.index('apply_deferred_ui_updates()')
        assert 'requestIfChanged(display_view_mode == DISPLAY_VIEW_MODULE_DETAIL ? display_view_arg : 0)' in ui
        navigation=function(source,'lv_open_module_summary').split('  display_view_mode =')[0]+'}\n'
        (OUT/'detail_navigation.inc.h').write_text(navigation,encoding='utf-8')
        exe=OUT/(name+'.exe')
        subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/EHsc','/std:c++17','/utf-8','/W4',
            '/I'+str(OUT),'/I'+str(ROOT/'tools/tests/usb_state_wait_stubs'),'/I'+str(folder/'src'),
            str(ROOT/'tools/tests/display_detail_exchange_native.cpp'),'/Fo'+str(OUT)+'/', '/Fe'+str(exe)],env=env,check=True)
        subprocess.run([str(exe)],check=True)
    assert len(set(headers))==1


if __name__=='__main__':
    main()
