"""Extract the production master-state serializer and a scratch-only stack reference."""
import hashlib
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
source = (ROOT/'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/MasterMqtt.inc.h').read_text(encoding='utf-8-sig')
start = source.index('static void mqtt_publish_state(')
end = source.index('\n}\n', start) + 3
function = source[start:end]
fmt = function[function.index('  const int written = snprintf('):function.index('\n  if (written')]
if hashlib.sha256(fmt.encode()).hexdigest() != '9783ce65bde0a6e6ccf816ea08885d2b43183b767a9e6a192aa822e7b81cee75':
    raise SystemExit('MQTT state format/arguments changed; review wire compatibility before updating this test')
begin = function.index('  // MQTT-task-owned scratch:')
end = function.index('  MqttPerfScope prepare', begin)
reference = function[:begin] + '  static constexpr size_t MQTT_STATE_PAYLOAD_BYTES = 2600;\n' + function[end:]
reference = reference.replace('mqtt_publish_state(', 'mqtt_publish_state_reference(', 1)
reference = reference.replace('  char* const payload = payload_storage.data();', '  char payload[MQTT_STATE_PAYLOAD_BYTES];')
out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
(out/'master_state.inc.h').write_text(reference+'\n'+function, encoding='utf-8')
print('PASS: extracted unchanged production wire formatter and scratch-only stack reference')
