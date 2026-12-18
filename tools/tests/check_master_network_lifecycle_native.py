"""Compile actual MCU network lifecycle functions against strict netif-lifetime adapters."""
import importlib.util
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'tools/tests/build-checks/network-lifecycle-native'
spec = importlib.util.spec_from_file_location('extract_master_functions', ROOT / 'tools/tests/check_master_p4_native.py')
extractor = importlib.util.module_from_spec(spec)
spec.loader.exec_module(extractor)


def main():
    source = ROOT / 'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'
    status = (source / 'WebStatus.inc.h').read_text(encoding='utf-8-sig')
    server = (source / 'WebServer.inc.h').read_text(encoding='utf-8-sig')
    functions = [extractor.extract_function(status, name) for name in ('stop_mdns_service', 'start_mdns_service')]
    functions += [extractor.extract_function(server, name) for name in
                  ('wifi_change_mode', 'wifi_start_setup_ap', 'wifi_start_sta_connect',
                   'wifi_pause_connection_for_scan', 'wifi_on_sta_connected', 'wifi_service_tick')]
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / 'network_lifecycle_actual.h').write_text('\n\n'.join(functions), encoding='utf-8')
    vc = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk = Path('C:/Program Files (x86)/Windows Kits/10')
    version = '10.0.26100.0'
    env = dict(os.environ)
    env['INCLUDE'] = ';'.join(str(p) for p in (vc / 'include', sdk / f'Include/{version}/ucrt',
                                            sdk / f'Include/{version}/shared', sdk / f'Include/{version}/um'))
    env['LIB'] = ';'.join(str(p) for p in (vc / 'lib/x64', sdk / f'Lib/{version}/ucrt/x64', sdk / f'Lib/{version}/um/x64'))
    for variant in ('s3', 'p4'):
        defines = ['/DCONFIG_IDF_TARGET_ESP32P4=1'] if variant == 'p4' else []
        exe = OUT / (variant + '.exe')
        subprocess.run([str(vc / 'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/utf-8', '/W4', '/wd4505', '/O2',
                        *defines, '/I' + str(OUT), '/I' + str(source),
                        str(ROOT / 'tools/tests/master_network_lifecycle_native.cpp'),
                        '/Fo' + str(OUT) + '/', '/Fe' + str(exe)], env=env, check=True)
        subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    main()
