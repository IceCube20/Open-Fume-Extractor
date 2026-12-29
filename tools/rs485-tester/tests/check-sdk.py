import json
import os
from pathlib import Path
import re
import shlex
import subprocess

root=Path(__file__).resolve().parent
build=root/'.build'
build.mkdir(exist_ok=True)
source=root.parent/'RS485_Tester_V280'
cli=Path(os.environ['ProgramFiles'])/'Arduino IDE/resources/app/lib/backend/resources/arduino-cli.exe'
result=subprocess.run([str(cli),'compile','--fqbn','esp32:esp32:esp32','--show-properties=expanded','--json',str(source)],capture_output=True,text=True,encoding='utf-8',check=True,timeout=90)
data=json.loads(result.stdout)
assert data['success']
props=dict(item.split('=',1) for item in data['builder_result']['build_properties'])
platform=Path(props['runtime.platform.path'])
includes=[source,Path(props['build.core.path']),Path(props['build.variant.path'])]
includes += [platform/'libraries'/lib/'src' for lib in ('LittleFS','FS','WiFi','Network','WebServer','DNSServer','AsyncUDP','Preferences','ESPmDNS','Update','NetworkClientSecure')]
recipe=props['recipe.cpp.o.pattern']
recipe=recipe.replace('{includes}',' '.join('"-I'+str(p)+'"' for p in includes))
recipe=recipe.replace('{source_file}',str(source/'RS485_Tester_V280.ino')).replace('{object_file}',str(root/'unused.o'))
recipe=recipe.replace('"@'+props['build.path']+'/build_opt.h"','').replace('"@'+props['build.path']+'/file_opts"','')
assert not re.search(r'\{[^}]+\}',recipe)
args=[p[1:-1] if p.startswith('"') and p.endswith('"') else p for p in shlex.split(recipe,posix=False)]
if not Path(args[0]).exists():args[0]+='.exe'
command=[args[0],'-fsyntax-only','-x','c++']
skip=False
for arg in args[1:]:
    if skip:skip=False
    elif arg=='-o':skip=True
    elif arg not in ('-c','-MMD'):command.append(arg)
(build/'sdk-command.json').write_text(json.dumps(command,indent=2),encoding='utf-8')
subprocess.run(command,cwd=source,check=True,timeout=180)
print('PASS: complete tester sketch and headers, installed ESP32 SDK, syntax only')
