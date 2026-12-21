"""Run actual scan methods and hotplug arbitration for every MCU source tree."""
import importlib.util
import os
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'tools/tests/build-checks/manual-scan-native'
spec = importlib.util.spec_from_file_location('extract_master', ROOT / 'tools/tests/check_master_p4_native.py')
extractor = importlib.util.module_from_spec(spec)
spec.loader.exec_module(extractor)


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    vc = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk = Path('C:/Program Files (x86)/Windows Kits/10')
    version = '10.0.26100.0'
    env = dict(os.environ)
    env['INCLUDE'] = ';'.join(str(p) for p in (vc / 'include', sdk / f'Include/{version}/ucrt',
                                              sdk / f'Include/{version}/shared', sdk / f'Include/{version}/um'))
    env['LIB'] = ';'.join(str(p) for p in (vc / 'lib/x64', sdk / f'Lib/{version}/ucrt/x64', sdk / f'Lib/{version}/um/x64'))
    for board in ('OpenFumeExtractorMCU_S3', 'OpenFumeExtractorMCU_P4', 'OpenFumeExtractorMCU_P4_POE'):
        code = (ROOT / 'OpenFumeExtractorMaster' / board / 'src/MasterScheduler.cpp').read_text(encoding='utf-8-sig')
        functions = [extractor.extract_function(code, name) for name in
                     ('requestScanKnownModules', 'requestStartupScan', 'pollStartupScan', 'startScanJob', 'pollScanJob')]
        condition = re.search(r'if \((pending_hotplug_scan_ &&[^\n]+)\) \{', code)[1]
        functions.append('bool MasterScheduler::hotplugDispatchDue(uint32_t now) const { return ' + condition + '; }')
        (OUT / 'generated_startup_scan.inc.h').write_text('\n\n'.join(functions), encoding='utf-8')
        exe = OUT / (board + '.exe')
        subprocess.run([str(vc / 'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/utf-8', '/W4', '/O2',
                        '/I' + str(OUT), str(ROOT / 'tools/tests/master_runtime_native/test_startup_scan.cpp'),
                        '/Fo' + str(OUT) + '/', '/Fe' + str(exe)], env=env, check=True)
        subprocess.run([str(exe)], check=True)
        print('PASS: actual manual scan / arbitration: ' + board)


if __name__ == '__main__':
    main()
