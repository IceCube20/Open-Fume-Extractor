"""Compile real certificate/storage code with host Mbed TLS 3.6.6."""
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[3] / 'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'
source = (root / 'OfeWebTls.cpp').read_text(encoding='utf-8')

def function(name):
    match = re.search(r'^(?:bool|time_t|void\*|esp_err_t) ' + re.escape(name) + r'\([^\n]*\) \{', source, re.M)
    if not match:
        raise ValueError(name)
    end = source.index('\n}', match.start()) + 2
    return source[match.start():end]

identity = source[source.index('struct OfeWebTls::Identity {'):source.index('\n};', source.index('struct OfeWebTls::Identity {')) + 3]
Path(sys.argv[1]).write_text('\n\n'.join([identity] + [function(name) for name in
    ('externalMemory', 'certificateTime', 'OfeWebTls::generateIdentity', 'OfeWebTls::prepareIdentity')]), encoding='utf-8')
mqtt = (root/'MasterMqtt.inc.h').read_text(encoding='utf-8')
start = mqtt.index('static bool mqtt_configure_client() {')
end = mqtt.index('\n}', start) + 2
Path(sys.argv[1]).with_name('generated_mqtt_tls.inc.h').write_text(mqtt[start:end], encoding='utf-8')
Path(sys.argv[1]).with_name('generated_https_start.inc.h').write_text(
    function('sdkServerTicketsAvailable')+'\n'+function('startSdkHttps'), encoding='utf-8')
