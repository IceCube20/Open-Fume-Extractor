"""Compile the actual Eco functions from all MCU source trees against fake IO."""
import os
from pathlib import Path
import re
import subprocess

ROOT=Path(__file__).resolve().parents[3]
HERE=Path(__file__).resolve().parent
OUT=ROOT/'tools/tests/build-checks/power-save-native'

def function(source,name):
    match=re.search(r'^(?:static |(?:bool|void) MasterScheduler::)[^\n]*\b'+name+r'\([^\n]*\)(?: const)? \{',source,re.M)
    start=match.start();end=source.index('{',start)+1;depth=1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}');end+=1
    return source[start:end]

def main():
    OUT.mkdir(parents=True,exist_ok=True)
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk=Path('C:/Program Files (x86)/Windows Kits/10');ver='10.0.26100.0'
    env=dict(os.environ)
    env['INCLUDE']=';'.join(str(p) for p in (vc/'include',sdk/f'Include/{ver}/ucrt',sdk/f'Include/{ver}/shared',sdk/f'Include/{ver}/um'))
    env['LIB']=';'.join(str(p) for p in (vc/'lib/x64',sdk/f'Lib/{ver}/ucrt/x64',sdk/f'Lib/{ver}/um/x64'))
    for name in ('OpenFumeExtractorMCU_S3','OpenFumeExtractorMCU_P4','OpenFumeExtractorMCU_P4_POE'):
        src=ROOT/'OpenFumeExtractorMaster'/name/'src';exe=OUT/(name+'.exe')
        scheduler=(src/'MasterScheduler.cpp').read_text(encoding='utf-8-sig')
        state=(src/'ModulePowerSaveState.h').read_text(encoding='utf-8-sig')
        methods=[function(state,'module_update_uptime')]
        methods += [function(scheduler,n) for n in ('setModulePowerSave','wakeModule','wakeFirmwareTarget','wakeAllModules',
                    'refreshPowerSaveActive','powerSaveIdle','updatePowerSave')]
        (OUT/'generated_power_save.inc.h').write_text('\n'.join(methods),encoding='utf-8')
        subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/EHsc','/std:c++17','/W4','/O2','/utf-8',
                        '/I'+str(ROOT/'tools/tests/display_hybrid_native/stubs'),'/I'+str(OUT),
                        str(HERE/'test_power_save.cpp'),'/Fo'+str(OUT)+'/', '/Fe'+str(exe)],env=env,check=True)
        subprocess.run([str(exe)],check=True)

if __name__=='__main__':main()
