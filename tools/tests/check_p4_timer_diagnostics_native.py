"""Exercise the P4 diagnostic model, atomic journal and SDK failure paths; no firmware build."""
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'tools/tests/build-checks/p4-timer-diagnostics-native'


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    vc = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk = Path('C:/Program Files (x86)/Windows Kits/10')
    version = '10.0.26100.0'
    env = dict(os.environ)
    env['INCLUDE'] = ';'.join(str(p) for p in (vc/'include', sdk/f'Include/{version}/ucrt', sdk/f'Include/{version}/shared', sdk/f'Include/{version}/um'))
    env['LIB'] = ';'.join(str(p) for p in (vc/'lib/x64', sdk/f'Lib/{version}/ucrt/x64', sdk/f'Lib/{version}/um/x64'))
    stubs = ROOT/'tools/tests/p4_timer_diagnostics_stubs'
    source = ROOT/'Module/DisplayModule_P4_800x480/src'
    for enabled in (1, 0):
        exe = OUT / f'timer-{enabled}.exe'
        subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++20', '/utf-8', '/W4', '/O2',
                        '/DOFE_P4_TIMER_DIAGNOSTICS='+str(enabled), '/FI'+str(stubs/'AtomicBuiltins.h'),
                        '/I'+str(stubs), '/I'+str(source),
                        str(ROOT/'tools/tests/p4_timer_diagnostics_native.cpp'), str(source/'OfeP4TimerDiagnostics.cpp'),
                        '/Fo'+str(OUT)+'/', '/Fe'+str(exe)], env=env, check=True)
        for fail_step in (range(8) if enabled else (0,)):
            subprocess.run([str(exe), str(fail_step)], check=True, timeout=30)


if __name__ == '__main__':
    main()
