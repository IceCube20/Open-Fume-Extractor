"""Compile real Link/search code and the real peripheral discovery reply builders."""
import os
from pathlib import Path
import re
import subprocess

ROOT=Path(__file__).resolve().parents[3]
HERE=Path(__file__).resolve().parent
OUT=ROOT/'tools/tests/build-checks/uid-discovery-native'
MODULES=('JbcBusModule','JbcUsbModule','FanIoModule','FanIoProModule','WellerZeroSmogModule',
         'UniversalRs232Module','ModbusRtuModule','DisplayModule_320x480',
         'DisplayModule_ST7796_320x480','DisplayModule_800x480','DisplayModule_P4_800x480')

def function(source,name):
    match=re.search(r'^static [^\n]*\b'+name+r'\([^\n]*\) \{',source,re.M)
    start=match.start();end=source.index('{',start)+1;depth=1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}');end+=1
    return source[start:end]

def main():
    OUT.mkdir(parents=True,exist_ok=True)
    policy=(ROOT/'Module/JbcBusModule/src/NodeDiscoveryPolicy.h').read_text(encoding='utf-8-sig')
    (OUT/'node-policy.inc.h').write_text(policy.replace('#include "Rs485PeripheralBus.h"',''),encoding='utf-8')
    fixtures=[];calls=[]
    for index,name in enumerate(MODULES):
        source=(ROOT/'Module'/name/(name+'.ino')).read_text(encoding='utf-8-sig')
        ns='module'+str(index)
        fixtures.append('namespace '+ns+''' {
MemoryStream stream;Link bus(stream);
static uint8_t module_addr=0x50;
static uint64_t identity_uid=0x500088EE45DF948CULL;
static uint64_t module_uid(){return identity_uid;}
static const uint8_t FW_MAJOR=1,FW_MINOR=0,FW_PATCH=1;
static const uint32_t MODULE_CAPS=CAP_FW_UPDATE,DISPLAY_NATIVE_CAP=CAP_DISPLAY_320X480,DISPLAY_HW_CAP=CAP_DISPLAY_800X480;
static uint32_t module_caps(){return MODULE_CAPS;}
static uint32_t advertised_caps(){return MODULE_CAPS;}
static bool fw_update_active=false;
static struct {bool update_active=false;} status;
'''+function(source,'discover_delay_ms')+'\n'+function(source,'send_discover_response')+'''
static void test(){
  bus.enableUidDiscovery(module_uid());Frame received;stream.inject(query(99,125));
  assert(bus.poll(received)&&received.cmd==CMD_DISCOVER_MODULES);
  send_discover_response(ADDR_MASTER,received.seq);
  const auto reply=decode(stream.tx);
  assert(reply.cmd==(CMD_DISCOVER_UID|0x80)&&reply.len==18);
  assert(reply.src==module_addr&&get_u64_le(reply.payload+2)==module_uid());
}
}
''')
        calls.append(ns+'::test();')
    (OUT/'module-fixtures.inc.h').write_text('\n'.join(fixtures)+'\nvoid testModuleReplies(){'+''.join(calls)+'}\n',encoding='utf-8')
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk=Path('C:/Program Files (x86)/Windows Kits/10');ver='10.0.26100.0'
    env=dict(os.environ)
    env['INCLUDE']=';'.join(str(p) for p in (vc/'include',sdk/f'Include/{ver}/ucrt',sdk/f'Include/{ver}/shared',sdk/f'Include/{ver}/um'))
    env['LIB']=';'.join(str(p) for p in (vc/'lib/x64',sdk/f'Lib/{ver}/ucrt/x64',sdk/f'Lib/{ver}/um/x64'))
    for name in ('OpenFumeExtractorMCU_S3','OpenFumeExtractorMCU_P4','OpenFumeExtractorMCU_P4_POE'):
        src=ROOT/'OpenFumeExtractorMaster'/name/'src';exe=OUT/(name+'.exe')
        scheduler=(src/'MasterScheduler.cpp').read_text(encoding='utf-8-sig')
        methods=[]
        for method in ('pollHotplugDiscovery','reserveDiscoveryWindow','reserveJoinWindow'):
            start=scheduler.index('void MasterScheduler::'+method+'(')
            end=scheduler.index('{',start)+1;depth=1
            while depth:
                depth+=(scheduler[end]=='{')-(scheduler[end]=='}');end+=1
            methods.append(scheduler[start:end])
        (OUT/'scheduler-methods.inc.h').write_text('\n'.join(methods),encoding='utf-8')
        subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/EHsc','/std:c++17','/W4','/wd4505','/O2','/utf-8',
                        '/I'+str(HERE),'/I'+str(ROOT/'tools/tests/display_hybrid_native/stubs'),
                        '/I'+str(src),'/I'+str(src/'bus'),
                        '/I'+str(OUT),str(HERE/'test.cpp'),
                        str(src/'bus/Rs485PeripheralBus.cpp'),'/Fo'+str(OUT)+'/', '/Fe'+str(exe)],env=env,check=True)
        subprocess.run([str(exe)],check=True)

if __name__=='__main__':main()
