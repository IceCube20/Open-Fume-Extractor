"""Exercise production locate transport, LED priority and all module receivers."""
import json
import argparse
import os
from pathlib import Path
import subprocess
from display_ui_invariants import function

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / 'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'
OUT = ROOT / 'tools/tests/build-checks/module-locate'


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    scheduler = (SRC / 'MasterScheduler.cpp').read_text(encoding='utf-8-sig')
    extracted = scheduler.replace('\nvoid MasterScheduler::', '\nstatic void MasterScheduler::').replace('\nbool MasterScheduler::', '\nstatic bool MasterScheduler::')
    (OUT / 'scheduler.inc.h').write_text('\n'.join(function(extracted, 'MasterScheduler::' + name).removeprefix('static ') for name in
        ('broadcastLedSync', 'setModuleLocate')), encoding='utf-8')
    web = (SRC / 'WebStatus.inc.h').read_text(encoding='utf-8-sig')
    (OUT / 'web.inc.h').write_text(function(web, 'module_effective_led_event'), encoding='utf-8')
    receivers = []
    calls = []
    for ino in (ROOT / 'Module').glob('*/*.ino'):
        source = ino.read_text(encoding='utf-8-sig')
        start = source.index('  if (req.dst == ADDR_BROADCAST && req.cmd == CMD_LOCATE_SYNC) {')
        end = source.index('\n  }', start) + len('\n  }')
        name = ino.stem
        receivers.append('namespace ' + name + ' {\nstatic uint8_t module_addr=0x30;\n'
            'static uint32_t last_master_ms=0;\nstatic OfeStatusLed ofe_status_leds;\n'
            'static void receive(const Frame& req) {\n' + source[start:end] + '\n}\n}\n')
        calls.append('check_receiver(' + name + '::receive, ' + name + '::ofe_status_leds);')
        for header, canonical in [('OfeModuleLocate.h', SRC / 'OfeModuleLocate.h'),
                                  ('Rs485PeripheralBus.h', SRC / 'bus/Rs485PeripheralBus.h'),
                                  ('OfeStatusLed.h', ROOT / 'Module/FanIoModule/src/OfeStatusLed.h')]:
            assert (ino.parent / 'src' / header).read_bytes() == canonical.read_bytes(), name + ' ' + header
        assert 'CAP_MODULE_LOCATE |' in source, name
    assert len(calls) == 11
    (OUT / 'receivers.inc.h').write_text('\n'.join(receivers), encoding='utf-8')
    (OUT / 'receiver_calls.inc.h').write_text('\n'.join(calls), encoding='utf-8')
    vc = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk = Path('C:/Program Files (x86)/Windows Kits/10'); version = '10.0.26100.0'
    env = dict(os.environ)
    env['INCLUDE'] = ';'.join(str(p) for p in (vc/'include', sdk/f'Include/{version}/ucrt', sdk/f'Include/{version}/shared', sdk/f'Include/{version}/um'))
    env['LIB'] = ';'.join(str(p) for p in (vc/'lib/x64', sdk/f'Lib/{version}/ucrt/x64', sdk/f'Lib/{version}/um/x64'))
    exe = OUT / 'locate.exe'
    subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/utf-8', '/W4', '/O2', '/D_CRT_SECURE_NO_WARNINGS',
        '/I'+str(SRC), '/I'+str(OUT), '/I'+str(ROOT/'tools/tests/mcu_capacity_native/stubs'),
        str(ROOT/'tools/tests/module_locate_native.cpp'), str(SRC/'ModuleRegistry.cpp'),
        '/Fo'+str(OUT)+'/', '/Fe'+str(exe)], env=env, check=True)
    subprocess.run([str(exe)], check=True)
    popup = OUT / 'popup.exe'
    subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/utf-8', '/W4', '/O2',
        '/I'+str(ROOT/'tools/tests/module_locate_stubs'), '/I'+str(ROOT/'tools/tests/display_mailbox_stubs'),
        '/I'+str(ROOT/'Module/DisplayModule_800x480/src'), str(ROOT/'tools/tests/module_locate_popup_native.cpp'),
        '/Fo'+str(OUT)+'/', '/Fe'+str(popup)], env=env, check=True)
    subprocess.run([str(popup)], check=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk-fanio', action='store_true')
    args = parser.parse_args()
    if args.sdk_fanio:
        from check_connection_monitor import syntax
        for name in ('FanIoModule', 'FanIoProModule'):
            db = ROOT / ('tools/tests/build-checks/led-dma-' + name + '/compile_commands.json')
            entries = json.loads(db.read_text())
            entry = next(e for e in entries if e['file'].endswith('.ino.cpp'))
            sketch = ROOT / 'Module' / name
            syntax(entry, sketch / (name + '.ino'), sketch)
    else:
        main()
