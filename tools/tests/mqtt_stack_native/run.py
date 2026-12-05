"""Compile and exercise the actual MQTT master-state function on the host."""
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[3]
HERE = Path(__file__).resolve().parent
OUT = ROOT/'tools/tests/build-checks/mqtt-stack-native'
VC = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
SDK = Path('C:/Program Files (x86)/Windows Kits/10')


def main():
    subprocess.run([sys.executable, str(HERE/'extract.py'), str(OUT)], check=True)
    env = dict(os.environ)
    env['INCLUDE'] = ';'.join(map(str, (VC/'include', SDK/'Include/10.0.26100.0/ucrt', SDK/'Include/10.0.26100.0/shared', SDK/'Include/10.0.26100.0/um')))
    env['LIB'] = ';'.join(map(str, (VC/'lib/x64', SDK/'Lib/10.0.26100.0/ucrt/x64', SDK/'Lib/10.0.26100.0/um/x64')))
    for variant in ('s3', 'p4'):
        exe = OUT/(variant+'.exe')
        command = [str(VC/'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/utf-8', '/W4', '/O2', '/D_CRT_SECURE_NO_WARNINGS']
        if variant == 'p4':
            command.append('/DCONFIG_IDF_TARGET_ESP32P4=1')
        command += ['/I'+str(ROOT/'tools/tests/mcu_mqtt_discovery_native/stubs'), '/I'+str(ROOT/'tools/tests/master_runtime_native/buffer_stubs'),
                    '/I'+str(ROOT/'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'), '/I'+str(OUT), str(HERE/'test.cpp'),
                    '/Fo'+str(OUT/(variant+'.obj')), '/Fe'+str(exe)]
        subprocess.run(command, env=env, check=True)
        for mode in ('psram', 'fallback', 'oom'):
            result = subprocess.run([str(exe), mode], env=env, capture_output=True, encoding='utf-8', check=True)
            messages = [json.loads(line) for line in result.stdout.splitlines() if line.startswith('{')]
            assert len(messages) == 4
            for message in messages:
                assert message['modules'] == 9 and message['alarm_count'] == 2
                assert message['fw'] == '2.1.70RC-Developer'
                assert message['network_transport'] in ('wifi', 'ethernet')
                assert message['alarms'] == ['one', 'two']
                assert message['main_input_name'] in ('IN1', '0x20 Ger\u00e4t "A"\\B')
            print(variant+': '+next(line for line in result.stdout.splitlines() if line.startswith('PASS:')))


if __name__ == '__main__':
    main()
