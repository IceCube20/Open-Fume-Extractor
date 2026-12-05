"""Production FIFO TX ownership plus actual Universal command/failsafe helpers."""
import os
from pathlib import Path
import subprocess
from display_ui_invariants import function

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'tools/tests/build-checks/local-uart-tx-native'


def main():
    OUT.mkdir(parents=True,exist_ok=True)
    headers=[]
    for module in ('UniversalRs232Module','ModbusRtuModule'):
        folder=ROOT/'Module'/module
        source=(folder/(module+'.ino')).read_text(encoding='utf-8')
        headers.append((folder/'src/OfeLocalUartTx.h').read_bytes())
        assert 'LOCAL.flush()' not in source and 'LOCAL.write(' not in source
        assert source.count('LOCAL.begin(')==source.count('LOCAL.setTxBufferSize(512);')==2
        begin=function(source,'handle_fw_begin')
        assert begin.index('local_tx.busy()')<begin.index('Update.begin(')
        assert 'local_tx_service();' in begin
        frame=function(source,'handle_frame')
        assert 'local_tx.busy() && (req.cmd == CMD_SAVE_CONFIG' in frame
        loop=source[source.index('\nvoid loop()'):]
        assert 'local_tx_service();' in loop
        if module=='UniversalRs232Module':
            names=('local_send_raw','local_send_line','profile_send_entity','output_off')
            (OUT/'universal_tx.inc.h').write_text('\n'.join(function(source,n) for n in names),encoding='utf-8')
    assert headers[0]==headers[1]
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk=Path('C:/Program Files (x86)/Windows Kits/10');ver='10.0.26100.0'
    env=dict(os.environ)
    env['INCLUDE']=';'.join(str(p) for p in (vc/'include',sdk/f'Include/{ver}/ucrt',sdk/f'Include/{ver}/shared',sdk/f'Include/{ver}/um'))
    env['LIB']=';'.join(str(p) for p in (vc/'lib/x64',sdk/f'Lib/{ver}/ucrt/x64',sdk/f'Lib/{ver}/um/x64'))
    exe=OUT/'test.exe'
    subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/EHsc','/std:c++17','/utf-8','/W4',
        '/I'+str(OUT),'/I'+str(ROOT/'tools/tests/uart_tx_stubs'),'/I'+str(ROOT/'Module/UniversalRs232Module/src'),
        str(ROOT/'tools/tests/local_uart_tx_native.cpp'),'/Fo'+str(OUT)+'/', '/Fe'+str(exe)],env=env,check=True)
    subprocess.run([str(exe)],check=True)


if __name__=='__main__':
    main()
