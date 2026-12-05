"""Compile the real parser/capture/JSON path, then feed its JSON into the real UI engine."""
import json
import os
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[3]
HERE=Path(__file__).resolve().parent
OUT=ROOT/'tools/tests/build-checks/rs485-length-native'


def main():
    OUT.mkdir(parents=True,exist_ok=True)
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk=Path('C:/Program Files (x86)/Windows Kits/10');ver='10.0.26100.0'
    env=dict(os.environ)
    env['INCLUDE']=';'.join(str(p) for p in (vc/'include',sdk/f'Include/{ver}/ucrt',sdk/f'Include/{ver}/shared',sdk/f'Include/{ver}/um'))
    env['LIB']=';'.join(str(p) for p in (vc/'lib/x64',sdk/f'Lib/{ver}/ucrt/x64',sdk/f'Lib/{ver}/um/x64'))
    for name in ('OpenFumeExtractorMCU_S3','OpenFumeExtractorMCU_P4','OpenFumeExtractorMCU_P4_POE'):
        src=ROOT/'OpenFumeExtractorMaster'/name/'src'
        web=(src/'WebDiagnostics.inc.h').read_text(encoding='utf-8-sig')
        start=web.index('static void web_handle_diagnostics_state() {')
        prefix=web[start:web.index('  HttpPerfScope build(',start)]
        (OUT/'web-cursor.inc.h').write_text(prefix+'observed_include=include_length_records;observed_after=length_after;\n}\n',encoding='utf-8')
        exe=OUT/(name+'.exe')
        common=[str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/EHsc','/std:c++17','/W4','/O2','/utf-8',
                '/I'+str(ROOT/'tools/tests/uid_discovery_native'),
                '/I'+str(ROOT/'tools/tests/display_mailbox_stubs'),'/I'+str(ROOT/'tools/tests/display_hybrid_native/stubs'),
                '/I'+str(src),'/I'+str(src/'bus'),'/I'+str(OUT)]
        subprocess.run(common+[str(HERE/'test.cpp'),str(src/'bus/Rs485PeripheralBus.cpp'),'/Fo'+str(OUT)+'/', '/Fe'+str(exe)],env=env,check=True)
        result=subprocess.run([str(exe)],text=True,capture_output=True,check=True)
        fixtures={row['case']:row['value']['ofe_length_capture'] for row in map(json.loads,result.stdout.splitlines())}
        assert len(fixtures['overflow']['records'])==8 and fixtures['overflow']['missing']==12
        assert fixtures['metadata']['records']==[] and not fixtures['metadata']['requested']
        assert fixtures['badcursor']['cursor_valid'] is False
        assert [r['sequence'] for r in fixtures['wrap']['records']]==[0xffffffff,0]
        file=OUT/(name+'.json');file.write_text(json.dumps(fixtures),encoding='utf-8')
        subprocess.run(['node',str(ROOT/'tools/tests/test_rs485_length_capture.cjs'),str(file)],check=True)
        print(name+': '+result.stderr.strip())
        if name=='OpenFumeExtractorMCU_S3':
            regression=OUT/'parser-regression.exe'
            subprocess.run(common+[str(ROOT/'tools/tests/request_wait_native/test_parser_length.cpp'),str(src/'bus/Rs485PeripheralBus.cpp'),
                                  '/Fo'+str(OUT)+'/', '/Fe'+str(regression)],env=env,check=True)
            subprocess.run([str(regression)],check=True)


if __name__=='__main__':
    main()
