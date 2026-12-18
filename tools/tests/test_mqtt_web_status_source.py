from pathlib import Path
import re
import unittest

from tools.tests.display_ui_invariants import function

ROOT=Path(__file__).resolve().parents[2]


class MqttWebStatusTests(unittest.TestCase):
    def test_web_cannot_touch_live_mqtt_socket(self):
        for name in ('OpenFumeExtractorMCU_S3','OpenFumeExtractorMCU_P4','OpenFumeExtractorMCU_P4_POE'):
            with self.subTest(mcu=name):
                src=ROOT/'OpenFumeExtractorMaster'/name/'src'
                for path in src.rglob('*'):
                    if path.suffix not in ('.h','.cpp') or path.name=='MasterMqtt.inc.h': continue
                    self.assertNotRegex(path.read_text(encoding='utf-8-sig'),r'\bmqtt_(?:client|tls_client|plain_client)\s*\.\s*\w+\s*\(',str(path))
                status=(src/'WebStatus.inc.h').read_text(encoding='utf-8-sig')
                line=next(line for line in status.splitlines() if 'mqtt_tls_verified\\' in line)
                self.assertIn('mqtt_tls_verified_snapshot.load(std::memory_order_relaxed)',line)
                self.assertNotIn('mqtt_tls_verify_enabled',line)

    def test_owner_publishes_connection_and_reset_paths(self):
        for name in ('OpenFumeExtractorMCU_S3','OpenFumeExtractorMCU_P4','OpenFumeExtractorMCU_P4_POE'):
            with self.subTest(mcu=name):
                src=ROOT/'OpenFumeExtractorMaster'/name/'src'
                globals_=(src/'MasterGlobals.inc.h').read_text(encoding='utf-8-sig')
                self.assertIn('static std::atomic<bool> mqtt_tls_verified_snapshot{false};',globals_)
                helper=function(globals_,'mqtt_cache_connection_status')
                self.assertIn('connected && mqtt_tls_enabled && mqtt_tls_verify_enabled',helper)
                self.assertNotRegex(helper,r'mqtt_client|malloc|xSemaphore|delay\(')
                mqtt=(src/'MasterMqtt.inc.h').read_text(encoding='utf-8-sig')
                configure=function(mqtt,'mqtt_configure_client')
                self.assertLess(configure.index('mqtt_cache_connection_status(false);'),configure.index('mqtt_tls_client.stop();'))
                connect=function(mqtt,'mqtt_connect_if_needed')
                self.assertIn('mqtt_cache_connection_status(true);',connect)
                self.assertLess(connect.index('mqtt_cache_connection_status(false);',connect.index('return true;')),connect.index('now - mqtt_next_connect_ms'))
                self.assertIn('mqtt_last_state = mqtt_client.state();\n  mqtt_cache_connection_status(ok);',connect)
                loop=function(mqtt,'mqtt_loop')
                self.assertIn('const bool connected = mqtt_client.connected();\n  mqtt_cache_connection_status(connected);\n  if (connected)',loop)
                for condition in ('if (mqtt_network_reconnect_requested.exchange(false))','if (mqtt_reconfigure_requested)','if (!mqtt_enabled)'):
                    self.assertIn(condition+' {\n    mqtt_cache_connection_status(false);',loop)
                service=function(mqtt,'mqtt_service_task')
                self.assertIn('if (guard.locked() && read && (needs_read || (!mqtt_enabled && !mqtt_client.connected()))) mqtt_loop();',service)
                self.assertLess(service.index('MasterReadScope read(needs_read);'), service.rindex('MqttConfigGuard guard;'))
