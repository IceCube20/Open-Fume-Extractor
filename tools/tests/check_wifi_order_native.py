"""Compile real MCU/display network handlers with loss and reordering injection."""
import os
from pathlib import Path
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'tools/tests/build-checks/wifi-order-native'
HYBRID=ROOT/'tools/tests/display_hybrid_native'


def main():
    OUT.mkdir(parents=True,exist_ok=True)
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk=Path('C:/Program Files (x86)/Windows Kits/10');version='10.0.26100.0'
    env=dict(os.environ)
    env['INCLUDE']=';'.join(str(p) for p in (vc/'include',sdk/f'Include/{version}/ucrt',sdk/f'Include/{version}/shared',sdk/f'Include/{version}/um'))
    env['LIB']=';'.join(str(p) for p in (vc/'lib/x64',sdk/f'Lib/{version}/ucrt/x64',sdk/f'Lib/{version}/um/x64'))
    cases=[('OpenFumeExtractorMCU_S3',n) for n in ('DisplayModule_320x480','DisplayModule_800x480',
            'DisplayModule_ST7796_320x480','DisplayModule_P4_800x480')]
    cases += [(n,'DisplayModule_P4_800x480') for n in ('OpenFumeExtractorMCU_P4','OpenFumeExtractorMCU_P4_POE')]
    for mcu,display in cases:
        subprocess.run([sys.executable,str(HYBRID/'extract_wifi_timing.py'),str(OUT/'generated_wifi_timing.inc.h'),display,mcu],check=True)
        src=ROOT/'OpenFumeExtractorMaster'/mcu/'src'
        exe=OUT/(mcu+'-'+display+'.exe')
        subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/EHsc','/std:c++17','/utf-8','/W4','/O2',
                        '/I'+str(OUT),'/I'+str(HYBRID),'/I'+str(HYBRID/'stubs'),
                        '/I'+str(ROOT/'Module'/display/'src'),'/I'+str(src/'bus'),str(ROOT/'tools/tests/wifi_order_native.cpp'),
                        str(src/'bus/Rs485PeripheralBus.cpp'),'/Fo'+str(OUT)+'/', '/Fe'+str(exe)],env=env,check=True)
        subprocess.run([str(exe)],check=True)
        print('PASS:',mcu,display,flush=True)


if __name__=='__main__':main()
