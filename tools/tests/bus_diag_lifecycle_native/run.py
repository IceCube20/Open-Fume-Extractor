"""Exercise production registry and diagnostic lifetime methods without ESP builds."""
import os
from pathlib import Path
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[3]
HERE=Path(__file__).resolve().parent
OUT=ROOT/'tools/tests/build-checks/bus-diag-lifecycle-native'

def method(text,name,kind):
    start=text.index(kind+' MasterScheduler::'+name+'(')
    end=text.index('{',start)+1;depth=1
    while depth:
        depth+=(text[end]=='{')-(text[end]=='}');end+=1
    return text[start:end]

def main():
    OUT.mkdir(parents=True,exist_ok=True)
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk=Path('C:/Program Files (x86)/Windows Kits/10');ver='10.0.26100.0'
    env=dict(os.environ)
    env['INCLUDE']=';'.join(str(p) for p in (vc/'include',sdk/f'Include/{ver}/ucrt',sdk/f'Include/{ver}/shared',sdk/f'Include/{ver}/um'))
    env['LIB']=';'.join(str(p) for p in (vc/'lib/x64',sdk/f'Lib/{ver}/ucrt/x64',sdk/f'Lib/{ver}/um/x64'))
    for name in ('OpenFumeExtractorMCU_S3','OpenFumeExtractorMCU_P4','OpenFumeExtractorMCU_P4_POE'):
        src=ROOT/'OpenFumeExtractorMaster'/name/'src';exe=OUT/(name+'.exe')
        cpp=(src/'MasterScheduler.cpp').read_text(encoding='utf-8-sig')
        header=(src/'MasterScheduler.h').read_text(encoding='utf-8-sig')
        diag=header[header.index('  struct BusModuleDiag {'):header.index('  struct TraceStats {')]
        (OUT/'diag-struct.inc.h').write_text(diag,encoding='utf-8')
        helper_start=cpp.index('static bool moduleTypeDefaultAddress(')
        default_address=cpp[helper_start:cpp.index('\n}',helper_start)+2]
        (OUT/'diag-methods.inc.h').write_text(default_address+'\n'+'\n'.join(method(cpp,n,k) for n,k in
            (('resetBusModuleDiag','bool'),('pruneScanModules','void'),('readInfo','bool'),
             ('invalidateModuleAfterFirmwareUpdate','void'),('confirmFirmwareRecoveryStatus','void'),
             ('readOutputStatus','bool'),('readIoStatus','bool'),('pollOfflineModules','void'),
             ('noticeDiscoveryResponse','void'))),encoding='utf-8')
        defines=[] if name.endswith('_S3') else ['/DCONFIG_IDF_TARGET_ESP32P4=1']
        subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/EHsc','/std:c++17','/W4','/O2','/utf-8',*defines,
                        '/I'+str(ROOT/'tools/tests/mcu_capacity_native/stubs'),'/I'+str(src),'/I'+str(OUT),
                        str(HERE/'test.cpp'),str(src/'ModuleRegistry.cpp'),'/Fo'+str(OUT)+'/', '/Fe'+str(exe)],env=env,check=True)
        subprocess.run([str(exe)],check=True)
    maintenance=ROOT/'tools/tests/request_wait_native'
    subprocess.run([sys.executable,str(maintenance/'extract_maintenance.py'),str(OUT/'generated_maintenance.inc.h')],check=True)
    exe=OUT/'maintenance.exe'
    subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/EHsc','/std:c++17','/W4','/O2','/utf-8',
                    '/I'+str(OUT),'/I'+str(ROOT/'tools/tests/display_hybrid_native/stubs'),
                    str(maintenance/'test_maintenance.cpp'),'/Fo'+str(OUT)+'/', '/Fe'+str(exe)],env=env,check=True)
    subprocess.run([str(exe)],check=True)

if __name__=='__main__':main()
