"""Guard the narrow MQTT stack reduction without changing its wire formatter."""
import hashlib
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT/'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'


class MqttStateStackTests(unittest.TestCase):
    def setUp(self):
        source = (SRC/'MasterMqtt.inc.h').read_text(encoding='utf-8-sig')
        begin = source.index('static void mqtt_publish_state(')
        self.function = source[begin:source.index('\n}\n', begin)+3]

    def test_fixed_scratch_is_reserved_before_nested_builders(self):
        code = self.function
        self.assertIn('static constexpr size_t MQTT_STATE_PAYLOAD_BYTES = 2600;', code)
        self.assertIn('static OfePsramTextBuffer payload_storage;', code)
        reservation = 'if (!payload_storage.reservePreferred(MQTT_STATE_PAYLOAD_BYTES - 1, MQTT_STATE_PAYLOAD_BYTES - 1)) return;'
        self.assertIn(reservation, code)
        self.assertLess(code.index(reservation), code.index('build_master_alarm_json()'))
        self.assertIn('char* const payload = payload_storage.data();', code)
        self.assertNotIn('char payload[', code)
        self.assertNotIn('sizeof(payload)', code)
        self.assertIn('(size_t)written < MQTT_STATE_PAYLOAD_BYTES', code)

    def test_wire_formatter_and_arguments_are_unchanged(self):
        code = self.function
        formatter = code[code.index('  const int written = snprintf('):code.index('\n  if (written')]
        # Model ownership changed; the wire fields, order and conversions did not.
        for model in ('registry', 'scheduler', 'extractor'):
            formatter = formatter.replace('master_read_' + model + '().', model + '.')
        self.assertEqual(hashlib.sha256(formatter.encode()).hexdigest(),
                         '9783ce65bde0a6e6ccf816ea08885d2b43183b767a9e6a192aa822e7b81cee75')

    def test_mqtt_task_is_not_enlarged_or_reprioritized(self):
        setup = (SRC/'MasterSetup.inc.h').read_text(encoding='utf-8-sig')
        self.assertIn('xTaskCreatePinnedToCore(mqtt_service_task, "mqtt", 8192, nullptr, 1, &mqtt_service_task_handle, 1);', setup)


if __name__ == '__main__':
    unittest.main()
