"""Exercise real network-only sends and async scheduling without hardware."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'tools/tests/build-checks/wifi-send-native'


def method(source, name):
    start = source.index('bool MasterScheduler::'+name+'(')
    end = source.index('{', start)+1
    depth = 1
    while depth:
        depth += (source[end] == '{')-(source[end] == '}')
        end += 1
    return source[start:end]


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    vc = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk = Path('C:/Program Files (x86)/Windows Kits/10'); version = '10.0.26100.0'
    env = dict(os.environ)
    env['INCLUDE'] = ';'.join(str(p) for p in (vc/'include', sdk/f'Include/{version}/ucrt', sdk/f'Include/{version}/shared', sdk/f'Include/{version}/um'))
    env['LIB'] = ';'.join(str(p) for p in (vc/'lib/x64', sdk/f'Lib/{version}/ucrt/x64', sdk/f'Lib/{version}/um/x64'))
    for name in ('OpenFumeExtractorMCU_S3', 'OpenFumeExtractorMCU_P4', 'OpenFumeExtractorMCU_P4_POE'):
        src = ROOT/'OpenFumeExtractorMaster'/name/'src'
        code = (src/'MasterScheduler.cpp').read_text(encoding='utf-8-sig')
        (OUT/'wifi_send_scheduler.inc.h').write_text(method(code, 'startAsyncDisplayRequest'), encoding='utf-8')
        exe = OUT/(name+'.exe')
        subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/utf-8', '/W4', '/O2',
                        '/I'+str(OUT), '/I'+str(src), '/I'+str(src/'bus'),
                        '/I'+str(ROOT/'tools/tests/display_hybrid_native/stubs'),
                        str(ROOT/'tools/tests/wifi_send_native.cpp'), str(src/'bus/Rs485PeripheralBus.cpp'),
                        '/Fo'+str(OUT)+'/', '/Fe'+str(exe)], env=env, check=True)
        subprocess.run([str(exe)], check=True)
    hybrid = ROOT/'tools/tests/display_hybrid_native'
    subprocess.run([sys.executable, str(hybrid/'extract_wifi_timing.py'), str(OUT/'generated_wifi_timing.inc.h')], check=True)
    src = ROOT/'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'
    exe = OUT/'wifi-timing.exe'
    subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/utf-8', '/W4', '/O2',
                    '/I'+str(OUT), '/I'+str(ROOT/'Module/DisplayModule_800x480/src'), '/I'+str(src/'bus'), '/I'+str(hybrid/'stubs'),
                    str(hybrid/'test_wifi_timing.cpp'), str(src/'bus/Rs485PeripheralBus.cpp'),
                    '/Fo'+str(OUT)+'/', '/Fe'+str(exe)], env=env, check=True)
    subprocess.run([str(exe)], check=True)


def sdk():
    from check_connection_monitor import syntax
    for name in ('OpenFumeExtractorMCU_S3', 'OpenFumeExtractorMCU_P4', 'OpenFumeExtractorMCU_P4_POE'):
        entries = json.loads((ROOT/'tools/tests/build-checks/community-release'/name/'compile_commands.json').read_text())
        sketch = ROOT/'OpenFumeExtractorMaster'/name
        for file in ('src/ModuleRegistry.cpp', 'src/MasterScheduler.cpp', 'src/MasterDisplayWifi.cpp', 'src/bus/Rs485PeripheralBus.cpp'):
            entry = next(e for e in entries if e['file'].endswith(Path(file).name))
            syntax(entry, sketch/file, sketch)
        entry = next(e for e in entries if e['file'].endswith('.ino.cpp'))
        syntax(entry, sketch/(name+'.ino'), sketch)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk', action='store_true')
    if parser.parse_args().sdk:
        sdk()
    else:
        main()
