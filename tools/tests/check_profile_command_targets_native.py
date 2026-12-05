"""Exercise both production encoders and the actual MCU command-target decoder."""
import os
from pathlib import Path
import subprocess
from display_ui_invariants import function

ROOT = Path(__file__).resolve().parents[2]

def main():
    out = ROOT / 'tools/tests/build-checks/profile-command-targets-native'
    out.mkdir(parents=True, exist_ok=True)
    vc = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk = Path('C:/Program Files (x86)/Windows Kits/10')
    ver = '10.0.26100.0'
    env = dict(os.environ)
    env['INCLUDE'] = ';'.join(str(p) for p in (vc/'include', sdk/f'Include/{ver}/ucrt', sdk/f'Include/{ver}/shared', sdk/f'Include/{ver}/um'))
    env['LIB'] = ';'.join(str(p) for p in (vc/'lib/x64', sdk/f'Lib/{ver}/ucrt/x64', sdk/f'Lib/{ver}/um/x64'))
    scheduler = (ROOT/'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/MasterScheduler.cpp').read_text(encoding='utf-8')
    for module in ('UniversalRs232Module', 'ModbusRtuModule'):
        source = (ROOT/'Module'/module/(module+'.ino')).read_text(encoding='utf-8')
        pieces = [function(source, 'append_profile_command_targets'), function(scheduler, 'universal_merge_entity_response')]
        (out/'generated_targets.inc.h').write_text('\n\n'.join(pieces), encoding='utf-8')
        exe = out/(module+'.exe')
        subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/utf-8', '/O2',
                        '/I'+str(out), str(ROOT/'tools/tests/profile_command_targets_native/test_targets.cpp'),
                        '/Fo'+str(out)+'/', '/Fe'+str(exe)], env=env, check=True)
        subprocess.run([str(exe)], check=True)

if __name__ == '__main__':
    main()
