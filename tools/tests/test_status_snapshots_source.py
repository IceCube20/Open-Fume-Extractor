"""Ownership integration checks complement the executable concurrency test."""
from pathlib import Path
import unittest
from tools.tests.display_ui_invariants import function

ROOT = Path(__file__).resolve().parents[2]
MCUS = ('OpenFumeExtractorMCU_S3', 'OpenFumeExtractorMCU_P4', 'OpenFumeExtractorMCU_P4_POE')
DISPLAYS = ('DisplayModule_320x480', 'DisplayModule_ST7796_320x480', 'DisplayModule_800x480', 'DisplayModule_P4_800x480')


class StatusSnapshotTests(unittest.TestCase):
    def test_generated_mcus_share_snapshot_and_owner_service(self):
        copies = []
        for name in MCUS:
            src = ROOT/'OpenFumeExtractorMaster'/name/'src'
            header = (src/'MasterReadSnapshot.h').read_bytes()
            copies.append(header)
            queue = (src/'MasterCommandQueue.inc.h').read_text(encoding='utf-8-sig')
            self.assertNotIn('MASTER_CMD_READ_SNAPSHOT', queue)
            self.assertIn('xSemaphoreTake(r.done, portMAX_DELAY);', queue)
            self.assertIn('master_read_command_generation.fetch_add', queue)
            loop = (src/'MasterLoop.inc.h').read_text(encoding='utf-8-sig')
            self.assertLess(loop.index('master_command_queue_process();'), loop.index('master_read_service();'))
            self.assertLess(loop.index('master_read_service();'), loop.index('module_update_pump();'))
        self.assertEqual(len(set(copies)), 1)

    def test_capture_is_owned_bounded_copy_not_network_work(self):
        src = ROOT/'OpenFumeExtractorMaster'/MCUS[0]/'src'
        header = (src/'MasterReadSnapshot.h').read_text()
        capture = function(header, 'master_read_capture')
        for forbidden in ('web.', 'mqtt_', 'delay(', 'portENTER_CRITICAL', 'String ', 'link_.'):
            self.assertNotIn(forbidden, capture)
        self.assertIn('registry.copyReadSnapshotTo(slot.models->modules)', capture)
        self.assertIn('slot.models->control = extractor;', capture)
        self.assertIn('scheduler.copyReadSnapshotTo(slot.models->scheduling)', capture)
        self.assertIn('MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT', capture)
        self.assertNotIn('MALLOC_CAP_INTERNAL', header)
        self.assertNotIn('master_command_submit', header)
        self.assertIn('uint32_t(millis() - started) >= 50U', header)

    def test_status_readers_fail_closed(self):
        for name in MCUS:
            src = ROOT/'OpenFumeExtractorMaster'/name/'src'
            status = (src/'WebStatus.inc.h').read_text(encoding='utf-8-sig')
            build = function(status, 'build_state_json')
            self.assertIn('MasterReadScope read;', build)
            self.assertIn('if (!read) { json.clear(); return false; }', build)
            mqtt = (src/'MasterMqtt.inc.h').read_text(encoding='utf-8-sig')
            for handler in ('web_handle_descriptors', 'web_handle_led_state'):
                body = function(mqtt, handler)
                self.assertIn('MasterReadScope read;', body)
                self.assertIn('web.send(503,', body)
                self.assertNotIn('registry.', body)
            cycle = function(mqtt, 'mqtt_publish_module_cycle_tick')
            self.assertIn('mqtt_state_module_uids[', cycle)
            self.assertNotIn('registry_index', cycle)

    def test_mqtt_capture_does_not_wait_with_config_lock(self):
        for name in MCUS:
            mqtt = (ROOT/'OpenFumeExtractorMaster'/name/'src/MasterMqtt.inc.h').read_text(encoding='utf-8-sig')
            body = function(mqtt, 'mqtt_service_task')
            prefix, suffix = body.split('MasterReadScope read(needs_read);')
            self.assertTrue(prefix.rstrip().endswith('{'))
            self.assertIn('MqttConfigGuard guard;', suffix)
            self.assertIn('&& read &&', suffix)
            self.assertIn('      }\n    }\n    vTaskDelay(', suffix)

    def test_display_pull_precedes_flags_and_gui(self):
        headers = []
        for name in DISPLAYS:
            folder = ROOT/'Module'/name
            headers.append((folder/'src/OfeDisplayStatusExchange.h').read_bytes())
            source = (folder/(name+'.ino')).read_text(encoding='utf-8-sig')
            ui = function(source, 'process_display_ui_once')
            self.assertLess(ui.index('status_exchange.tryPull()'), ui.index('status_exchange.takeFlags()'))
            self.assertLess(ui.index('status_exchange.takeFlags()'), ui.index('apply_deferred_ui_updates()'))
            frame = function(source, 'handle_frame')
            self.assertLess(frame.index('status_guard(status_exchange'), frame.index('display_wifi.handleConfig(req)'))
            self.assertIn('status_exchange.deferFlags(flags)', function(source, 'ui_defer_flags'))
            self.assertIn('status_exchange.requestDismissUpdate()', function(source, 'bus_update_clear_state'))
            self.assertIn('static std::atomic<uint32_t> last_master_ms{0};', source)
        self.assertEqual(len(set(headers)), 1)

    def test_display_model_has_no_pointer_members(self):
        header = (ROOT/'Module/DisplayModule_800x480/src/OfeDisplayStatusExchange.h').read_text()
        state = header.split('  struct State {', 1)[1].split('\n  };', 1)[0]
        self.assertNotIn('*', state)
        self.assertIn('std::is_trivially_copyable<State>', header)
        self.assertIn('xSemaphoreTake(mutex_, 0)', header)
        self.assertNotIn('ATOMIC_INT_LOCK_FREE', header)


if __name__ == '__main__':
    unittest.main()
