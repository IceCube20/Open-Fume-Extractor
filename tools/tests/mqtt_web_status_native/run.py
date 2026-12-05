"""Exercise the actual MQTT metadata line without a socket call from Web/HA."""
import os
from pathlib import Path
import re
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[3]
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'tools/tests'))
from display_ui_invariants import function


def main():
    out=ROOT/'tools/tests/build-checks/mqtt-web-status-native'
    out.mkdir(parents=True,exist_ok=True)
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk=Path('C:/Program Files (x86)/Windows Kits/10'); ver='10.0.26100.0'
    env=dict(os.environ)
    env['INCLUDE']=';'.join(str(p) for p in (vc/'include',sdk/f'Include/{ver}/ucrt',sdk/f'Include/{ver}/shared',sdk/f'Include/{ver}/um'))
    env['LIB']=';'.join(str(p) for p in (vc/'lib/x64',sdk/f'Lib/{ver}/ucrt/x64',sdk/f'Lib/{ver}/um/x64'))
    for name in ('OpenFumeExtractorMCU_S3','OpenFumeExtractorMCU_P4','OpenFumeExtractorMCU_P4_POE'):
        src=ROOT/'OpenFumeExtractorMaster'/name/'src'
        globals_=(src/'MasterGlobals.inc.h').read_text(encoding='utf-8-sig')
        state=(src/'WebStatus.inc.h').read_text(encoding='utf-8-sig')
        line=next(line.strip() for line in state.splitlines() if 'json += ",\\\"mqtt_tls_verified\\\":' in line)
        expression='mqtt_tls_verified_snapshot.load(std::memory_order_relaxed)'
        assert expression in line and 'mqtt_client.' not in line
        old=line.replace(expression,'(mqtt_tls_enabled && mqtt_tls_verify_enabled && mqtt_client.connected())')
        declaration=re.search(r'^static std::atomic<bool> mqtt_tls_verified_snapshot\{false\};$',globals_,re.M)[0]
        generated=declaration+'\n'+function(globals_,'mqtt_cache_connection_status')
        for symbol,body in (('web_status',line),('old_web_status',old)):
            generated+='\nstatic std::string '+symbol+'(){std::string json;'+body+'return json.substr(1);}\n'
        (out/'status.inc.h').write_text(generated,encoding='utf-8')
        exe=out/(name+'.exe')
        subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/EHsc','/std:c++17','/W4','/O2',
                        '/I'+str(out),str(HERE/'test.cpp'),'/Fo'+str(out/(name+'.obj')),'/Fe'+str(exe)],env=env,check=True)
        subprocess.run([str(exe)],check=True)


if __name__=='__main__':
    main()
