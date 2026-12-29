"""Build/test shared diagnostics only; never build or flash device firmware."""
import os
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'tools/tests/build-checks/node-diagnostics-native'


def main():
    OUT.mkdir(parents=True,exist_ok=True)
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk=Path('C:/Program Files (x86)/Windows Kits/10')
    version='10.0.26100.0'
    env=dict(os.environ)
    env['INCLUDE']=';'.join(str(p) for p in (vc/'include',sdk/f'Include/{version}/ucrt',sdk/f'Include/{version}/shared',sdk/f'Include/{version}/um'))
    env['LIB']=';'.join(str(p) for p in (vc/'lib/x64',sdk/f'Lib/{version}/ucrt/x64',sdk/f'Lib/{version}/um/x64'))
    folders=[p/'src' for p in (ROOT/'Module').iterdir() if (p/(p.name+'.ino')).exists()]
    folders += [ROOT/'OpenFumeExtractorMaster'/p/'src' for p in ('OpenFumeExtractorMCU_S3','OpenFumeExtractorMCU_P4','OpenFumeExtractorMCU_P4_POE')]
    for folder in folders:
        for header in ('NodeDiagnostics.h','NodeFaults.h'):
            assert (folder/header).read_bytes()==(ROOT/'Module/FanIoModule/src'/header).read_bytes(),folder
    for name,flags in (('xtensa',[]),('riscv',['/DTEST_RISCV=1']),('disabled',['/DCONFIG_ESP_COREDUMP_ENABLE_TO_FLASH=0'])):
        exe=OUT/(name+'.exe')
        subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/EHsc','/std:c++17','/W4','/O2',*flags,
                        '/I'+str(ROOT/'tools/tests/node_diagnostics_stubs'),'/I'+str(ROOT/'Module/FanIoModule/src'),
                        str(ROOT/'tools/tests/node_diagnostics_native.cpp'),'/Fo'+str(OUT)+'/', '/Fe'+str(exe)],env=env,check=True)
        subprocess.run([str(exe)],check=True,timeout=30)


if __name__=='__main__':main()
