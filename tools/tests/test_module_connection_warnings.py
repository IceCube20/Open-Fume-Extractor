"""Connection preferences never replace the MCU's required-output safety policy."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
MCU = ROOT / 'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'


class ConnectionWarningTests(unittest.TestCase):
    def test_bridges_report_missing_device_before_first_response(self):
        for name in ('UniversalRs232Module', 'ModbusRtuModule'):
            source = (ROOT / 'Module' / name / (name + '.ino')).read_text(encoding='utf-8')
            with self.subTest(module=name):
                self.assertIn('if (!local_device_online_now(now)) fault_mask |= FAULT_LOCAL_UART_INACTIVE;', source)
                self.assertNotIn('if (last_local_rx_ms && !local_device_online_now(now))', source)
                self.assertIn('append_entity_bool_safe(resp.payload, o, 1, local_device_online_now(), age)', source)

    def test_single_policy_for_web_and_display_alarms(self):
        web = (MCU / 'WebStatus.inc.h').read_text(encoding='utf-8')
        scheduler = (MCU / 'MasterScheduler.cpp').read_text(encoding='utf-8')
        self.assertIn('const auto alarm = master_read_scheduler().moduleAlarmState(m);', web)
        self.assertIn('const auto alarm = moduleAlarmState(rec);', scheduler)
        self.assertIn('DISPLAY_ALARM_WELLER_LINK, rec.weller_uart_age_sec, alarm.connection_error', scheduler)
        self.assertIn('"Weller link disconnected"), alarm.connection_error', web)

    def test_authenticated_serialized_and_verified_setting(self):
        server = (MCU / 'WebServer.inc.h').read_text(encoding='utf-8')
        self.assertIn('if (web_require_auth()) web_handle_connection_warnings()', server)
        commands = (MCU / 'MasterCommandQueue.inc.h').read_text(encoding='utf-8')
        self.assertIn('scheduler.setConnectionWarnings(r.qw1, r.flag1)', commands)
        scheduler = (MCU / 'MasterScheduler.cpp').read_text(encoding='utf-8')
        setter = scheduler.split('bool MasterScheduler::setConnectionWarnings(', 1)[1].split('\nbool ', 1)[0]
        self.assertLess(setter.index('if (!saved) return false'), setter.index('rec->connection_warnings_muted ='))
        self.assertIn('system_alarm_sample_valid_ = false', setter)
        web = (MCU / 'WebStatus.inc.h').read_text(encoding='utf-8')
        self.assertIn('prefs.getBool(\n      MasterSettingsStore::moduleConnectionWarningKey(m.uid).c_str(), false)', web)
        self.assertIn('onchange="saveConnectionWarnings(this)"', web)

    def test_compatible_bounded_health_transport(self):
        scheduler = (MCU / 'MasterScheduler.cpp').read_text(encoding='utf-8')
        self.assertIn('ofe_module_health::live(alarm.warning(), alarm.error())', scheduler)
        self.assertIn('ofe_module_health::metrics(alarm.warning(), alarm.error())', scheduler)
        for folder in sorted((ROOT / 'Module').glob('DisplayModule_*')):
            if not folder.is_dir():
                continue
            with self.subTest(display=folder.name):
                health = folder / 'src/DisplayModuleHealth.h'
                self.assertEqual(health.read_bytes(), (MCU / 'DisplayModuleHealth.h').read_bytes())
                source = (folder / 'src/OfeDisplayModuleCardsUi.inc.h').read_text()
                self.assertIn('module.flags & SUMMARY_KNOWN', source)
                self.assertIn('state.flags & METRICS_KNOWN', source)
                self.assertIn('module.live_io_flags & LIVE_KNOWN', source)
                self.assertNotIn('FAST_FLAG_ERROR_PENDING', source)
                self.assertIn('status.master_alarm_critical_mask & (1U << i)', source)

    def test_optional_bridge_links_and_separate_control_column(self):
        policy = (MCU / 'ModuleAlarmPolicy.h').read_text()
        support = policy.split('inline bool supportsConnectionWarning(', 1)[1].split('inline State', 1)[0]
        self.assertIn('MODULE_UNIVERSAL_RS232', support)
        self.assertIn('MODULE_MODBUS_RTU', support)
        self.assertIn('if (local_link_fault && !required) state.faults &= 0xFFFEU;', policy)
        scheduler = (MCU / 'MasterScheduler.cpp').read_text()
        self.assertIn('s.faults = alarm.faults;', scheduler)
        web = (MCU / 'WebStatus.inc.h').read_text(encoding='utf-8')
        self.assertIn('data-i18n="connection_monitoring"', web)
        self.assertIn('colspan="15"', web)

    def test_compact_monitor_checkbox_without_redundant_state_text(self):
        web = (MCU / 'WebStatus.inc.h').read_text(encoding='utf-8')
        row = next(line for line in web.splitlines() if line.startswith("let rows='';(d.modules"))
        self.assertIn('class="connection-monitor-control"', row)
        self.assertIn('class="connection-monitor-toggle"', row)
        self.assertNotIn("connection_warnings_enabled!==false?t('on'):t('off')", row)
        self.assertIn('width:18px;height:18px;min-height:18px;margin:0;padding:0', web)
        self.assertIn('m.online&&m.connection_warnings_supported?', row)

    def test_physical_monitor_helpers_and_filtered_web_leds(self):
        for name in ('JbcBusModule', 'JbcUsbModule', 'WellerZeroSmogModule', 'UniversalRs232Module', 'ModbusRtuModule'):
            for header in ('OfeConnectionMonitor.h', 'OfeConnectionLed.h'):
                self.assertEqual((ROOT/'Module'/name/'src'/header).read_bytes(), (MCU/header).read_bytes())
            source=(ROOT/'Module'/name/(name+'.ino')).read_text(encoding='utf-8-sig')
            self.assertIn('if (req.src == ADDR_MASTER) connection_monitor.sync(', source)
            self.assertIn('setModuleEvent(ofe_connection_event(', source)
        scheduler=(MCU/'MasterScheduler.cpp').read_text()
        self.assertIn('uint8_t payload[ofe_connection::SYNC_BYTES];', scheduler)
        self.assertIn('ofe_connection::initialize(payload);', scheduler)
        self.assertIn('last_led_sync_ms_ = millis() - 1000UL;', scheduler)
        for name in ('WebStatus.inc.h', 'MasterMqtt.inc.h'):
            self.assertIn(': module_effective_led_event(m);', (MCU/name).read_text(encoding='utf-8-sig'))
        web=(MCU/'WebStatus.inc.h').read_text(encoding='utf-8-sig')
        self.assertIn('json += m.io_fault_mask;', web)
        self.assertIn('json += m.output_fault_mask;', web)


if __name__ == '__main__':
    unittest.main()
