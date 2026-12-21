"""Run real setup password/login/security handlers; no MCU build or flash."""
import os
from pathlib import Path
import subprocess
from display_ui_invariants import function

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT/'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'
OUT = ROOT/'tools/tests/build-checks/setup-auth'


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    config = (SRC/'WebConfig.inc.h').read_text(encoding='utf-8-sig')
    names = ('web_password_change_error_redirect', 'web_handle_config_password',
             'web_handle_setup_login_page', 'web_handle_setup_login')
    (OUT/'setup_config.inc.h').write_text('\n'.join(function(config,n) for n in names), encoding='utf-8')
    vc = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk = Path('C:/Program Files (x86)/Windows Kits/10'); ver = '10.0.26100.0'
    env = dict(os.environ)
    env['INCLUDE'] = ';'.join(str(p) for p in (vc/'include',sdk/f'Include/{ver}/ucrt',sdk/f'Include/{ver}/shared',sdk/f'Include/{ver}/um'))
    env['LIB'] = ';'.join(str(p) for p in (vc/'lib/x64',sdk/f'Lib/{ver}/ucrt/x64',sdk/f'Lib/{ver}/um/x64'))
    for tls in (0,1):
        exe = OUT/f'auth-{tls}.exe'
        subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/EHsc','/std:c++17','/utf-8','/W4','/O2',
            f'/DOFE_WEB_HTTPS_ENABLE={tls}','/I'+str(SRC),'/I'+str(OUT),
            str(ROOT/'tools/tests/setup_auth_native.cpp'),'/Fo'+str(OUT)+'/', '/Fe'+str(exe)],env=env,check=True)
        subprocess.run([str(exe),str(OUT)],check=True)
    for board in ('OpenFumeExtractorMCU_P4','OpenFumeExtractorMCU_P4_POE'):
        for name in ('WebSetupSession.h','WebSecurity.inc.h','WebConfig.inc.h','WebServer.inc.h','MasterNetwork.inc.h'):
            assert (ROOT/'OpenFumeExtractorMaster'/board/'src'/name).read_bytes()==(SRC/name).read_bytes(),(board,name)


if __name__ == '__main__':
    main()
