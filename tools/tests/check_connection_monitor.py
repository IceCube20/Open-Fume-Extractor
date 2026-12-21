"""Check real connection-monitor transport and module/MCU LED policies without flashing."""
import argparse
import json
import os
from pathlib import Path
import subprocess
from display_ui_invariants import function

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT/'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'
OUT = ROOT/'tools/tests/build-checks/connection-monitor'
MODULES = ('JbcBusModule','JbcUsbModule','WellerZeroSmogModule','UniversalRs232Module','ModbusRtuModule')


def native():
    OUT.mkdir(parents=True,exist_ok=True)
    web=(SRC/'WebStatus.inc.h').read_text(encoding='utf-8-sig')
    (OUT/'module_web_led.inc.h').write_text(function(web,'module_effective_led_event'),encoding='utf-8')
    receivers=[]
    for name in MODULES:
        source=(ROOT/'Module'/name/(name+'.ino')).read_text(encoding='utf-8-sig')
        receivers.append('namespace '+name+' {\nstatic uint8_t module_addr=0x30;\nstatic uint32_t last_master_ms=0;\nstatic constexpr uint32_t OFE_STATUS_LED_MASTER_TIMEOUT_MS=8000;\nstatic ofe_connection::Policy connection_monitor;\nstatic OfeStatusLed ofe_status_leds;\nstatic uint8_t status_led_sync_brightness(uint8_t n){return n;}\n'+function(source,'handle_led_sync')+'\n}\n')
        for header in ('OfeConnectionMonitor.h','OfeConnectionLed.h'):
            assert (ROOT/'Module'/name/'src'/header).read_bytes()==(SRC/header).read_bytes()
    (OUT/'module_led_sync.inc.h').write_text('\n'.join(receivers),encoding='utf-8')
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk=Path('C:/Program Files (x86)/Windows Kits/10');version='10.0.26100.0'
    env=dict(os.environ)
    env['INCLUDE']=';'.join(str(p) for p in (vc/'include',sdk/f'Include/{version}/ucrt',sdk/f'Include/{version}/shared',sdk/f'Include/{version}/um'))
    env['LIB']=';'.join(str(p) for p in (vc/'lib/x64',sdk/f'Lib/{version}/ucrt/x64',sdk/f'Lib/{version}/um/x64'))
    exe=OUT/'connection.exe'
    subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/EHsc','/std:c++17','/utf-8','/W4','/O2','/D_CRT_SECURE_NO_WARNINGS',
                    '/I'+str(SRC),'/I'+str(OUT),'/I'+str(ROOT/'tools/tests/mcu_capacity_native/stubs'),
                    str(ROOT/'tools/tests/connection_monitor_native.cpp'),str(SRC/'ModuleRegistry.cpp'),
                    '/Fo'+str(OUT)+'/', '/Fe'+str(exe)],env=env,check=True)
    subprocess.run([str(exe)],check=True)
    subprocess.run([os.sys.executable,str(ROOT/'tools/tests/mcu_capacity_native/extract.py')],check=True)
    capacity=ROOT/'tools/tests/mcu_capacity_native'
    for variant,defines in (('s3',[]),('p4',['/DCONFIG_IDF_TARGET_ESP32P4=1'])):
        for name in ('test_module_alarms','test_status_led_alarms'):
            binary=OUT/(name+'-'+variant+'.exe')
            sources=[str(capacity/(name+'.cpp')),str(SRC/'ModuleRegistry.cpp')]
            if name=='test_module_alarms':sources.append(str(SRC/'EntityPresentation.cpp'))
            subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/EHsc','/std:c++17','/utf-8','/W3','/O2','/D_CRT_SECURE_NO_WARNINGS',
                            *defines,'/I'+str(SRC),'/I'+str(ROOT/'tools/tests/build-checks/mcu-capacity-native'),'/I'+str(capacity/'stubs'),
                            *sources,'/Fo'+str(OUT)+'/', '/Fe'+str(binary)],env=env,check=True)
            subprocess.run([str(binary)],check=True)


def syntax(entry,source,include):
    command=[];skip=False
    for arg in entry['arguments']:
        if skip: skip=False;continue
        if arg in ('-o','-MF','-MT','-MQ'): skip=True;continue
        if arg in ('-MMD','-MD','-MP','-c') or arg==entry['file']:continue
        command.append(arg)
    command.insert(1,'-I'+str(include))
    command+=['-fsyntax-only']
    if source.suffix=='.ino':command+=['-x','c++']
    subprocess.run(command+[str(source)],cwd=entry['directory'],check=True)
    print('PASS: SDK syntax',source.parent.name,source.name,flush=True)


def sdk():
    databases=ROOT/'tools/tests/build-checks'
    for profile in ('OpenFumeExtractorMCU_S3','OpenFumeExtractorMCU_P4','OpenFumeExtractorMCU_P4_POE'):
        entries=json.loads((databases/'community-release'/profile/'compile_commands.json').read_text())
        sketch=ROOT/'OpenFumeExtractorMaster'/profile
        entry=next(e for e in entries if e['file'].endswith('MasterScheduler.cpp'))
        syntax(entry,sketch/'src/MasterScheduler.cpp',sketch)
        entry=next(e for e in entries if e['file'].endswith('.ino.cpp'))
        syntax(entry,sketch/(profile+'.ino'),sketch)
    for module in MODULES:
        db=(databases/'community-release/OpenFumeExtractorMCU_S3/compile_commands.json') if module=='JbcUsbModule' else databases/'wo-UniversalRs232Module/compile_commands.json'
        entries=json.loads(db.read_text());entry=next(e for e in entries if e['file'].endswith('.ino.cpp'))
        sketch=ROOT/'Module'/module
        source=sketch/(module+'.ino')
        if module=='JbcUsbModule':
            # Arduino normally inserts these two forward declarations. The
            # syntax-only invocation uses the current .ino, not a stale build.
            current=source.read_text(encoding='utf-8-sig')
            prototypes='\n'.join(function(current,name).split('{',1)[0].strip()+';' for name in ('recompute_work_masks','jbc_u32_from_le'))
            marker='static void ofe_keep_module_fw_signature() __attribute__((noinline));'
            assert current.count(marker)==1
            source=OUT/(module+'.cpp');OUT.mkdir(parents=True,exist_ok=True)
            source.write_text(current.replace(marker,marker+'\n'+prototypes),encoding='utf-8')
        syntax(entry,source,sketch)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--sdk',action='store_true');args=parser.parse_args()
    if args.sdk:sdk()
    else:native()
