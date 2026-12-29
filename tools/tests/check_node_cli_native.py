"""Run the actual shared node CLI protocol; no firmware build or upload."""
import os
from pathlib import Path
import subprocess
ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'tools/tests/build-checks/node-cli-native'
def main():
    OUT.mkdir(parents=True,exist_ok=True)
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk=Path('C:/Program Files (x86)/Windows Kits/10'); version='10.0.26100.0'
    env=dict(os.environ)
    env['INCLUDE']=';'.join(str(p) for p in (vc/'include',sdk/f'Include/{version}/ucrt',sdk/f'Include/{version}/shared',sdk/f'Include/{version}/um'))
    env['LIB']=';'.join(str(p) for p in (vc/'lib/x64',sdk/f'Lib/{version}/ucrt/x64',sdk/f'Lib/{version}/um/x64'))
    exe=OUT/'node-cli.exe'
    subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/EHsc','/std:c++17','/W4','/O2',
                    '/I'+str(ROOT/'Module/FanIoModule/src'),str(ROOT/'tools/tests/node_cli_native.cpp'),
                    '/Fo'+str(OUT)+'/', '/Fe'+str(exe)],env=env,check=True)
    subprocess.run([str(exe)],check=True,timeout=30)
    text=(ROOT/'Module/FanIoModule/src/FanIoCli.inc.h').read_text()
    execute=text[text.index('static void fan_cli_execute('):text.index('static void fan_cli_handle(')]
    (OUT/'fanio_cli_execute.inc.h').write_text(execute,encoding='utf-8')
    exe=OUT/'fanio-cli.exe'
    subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/EHsc','/std:c++17','/W4','/O2',
                    '/I'+str(ROOT/'Module/FanIoModule/src'),'/I'+str(OUT),str(ROOT/'tools/tests/fanio_cli_native.cpp'),
                    '/Fo'+str(OUT)+'/', '/Fe'+str(exe)],env=env,check=True)
    subprocess.run([str(exe)],check=True,timeout=30)
    common=ROOT/'Module/FanIoProModule/src'
    text=(common/'OfeNodeCliModule.inc.h').read_text()
    (OUT/'node_cli_execute.inc.h').write_text(text[text.index('static void node_cli_execute('):text.index('static void node_cli_handle(')],encoding='utf-8')
    display=(ROOT/'Module/DisplayModule_P4_800x480/src/OfeDisplayNodeCli.inc.h').read_text()
    (OUT/'display_cli_execute.inc.h').write_text(display[display.index('static void display_node_cli_publish_stats('):display.index('static void display_node_cli_handle(')],encoding='utf-8')
    for name in ('FanIoProModule','JbcBusModule','JbcUsbModule','WellerZeroSmogModule','UniversalRs232Module','ModbusRtuModule','display'):
        flags=[]
        if name=='display':
            flags=['/DOFE_TEST_DISPLAY=1']
        else:
            adapter=(ROOT/'Module'/name/'src/NodeCliAdapter.inc.h').read_text().split('#include "OfeNodeCliModule.inc.h"')[0]
            (OUT/'node_cli_adapter_test.inc.h').write_text(adapter,encoding='utf-8')
        exe=OUT/(name+'-cli.exe')
        subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/EHsc','/std:c++17','/W3','/O2',*flags,
                        '/I'+str(common),'/I'+str(ROOT/'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'),
                        '/I'+str(OUT),str(ROOT/'tools/tests/node_cli_rollout_native.cpp'),
                        '/Fo'+str(OUT)+'/', '/Fe'+str(exe)],env=env,check=True)
        subprocess.run([str(exe)],check=True,timeout=30)
    text=(ROOT/'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/MasterCliQueries.inc.h').read_text()
    start=text.index('static void master_cli_print_help(')
    end=text.index('\n}\n',start)+3
    (OUT/'mcu_cli_help.inc.h').write_text(text[start:end],encoding='utf-8')
    (OUT/'mcu_cli_query_dispatch.inc.h').write_text(text[text.index('enum class MasterCliQuery'):],encoding='utf-8')
    exe=OUT/'mcu-cli.exe'
    subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/EHsc','/std:c++17','/W4','/O2',
                    '/I'+str(ROOT/'tools/tests/node_cli_stubs'),'/I'+str(ROOT/'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'),
                    '/I'+str(OUT),str(ROOT/'tools/tests/mcu_cli_queries_native.cpp'),
                    '/Fo'+str(OUT)+'/', '/Fe'+str(exe)],env=env,check=True)
    subprocess.run([str(exe)],check=True,timeout=30)
if __name__=='__main__':main()
