"""Keep the local RGB diagnostics observational and out of the rendering path."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
BOARDS = ('DisplayModule_800x480', 'DisplayModule_P4_800x480')


class DisplayTransportDiagnosticsTests(unittest.TestCase):
    def test_helpers_match_between_rgb_displays(self):
        for name in ('OfeDisplayTransportDiagnostics.h', 'OfeDisplayTransportDiagnosticsCli.inc.h',
                     'OfeDisplayStatusExchange.h', 'OfeDisplayDetailExchange.h'):
            self.assertEqual(*( (ROOT/'Module'/board/'src'/name).read_bytes() for board in BOARDS))

    def test_only_mutex_acquisition_is_timed(self):
        for board in BOARDS:
            for kind in ('Status', 'Detail'):
                text = (ROOT/'Module'/board/'src'/f'OfeDisplay{kind}Exchange.h').read_text()
                guard = text.split('class TransportGuard', 1)[1]
                self.assertLess(guard.index('esp_timer_get_time()'), guard.index('xSemaphoreTake('))
                self.assertLess(guard.index('xSemaphoreTake('), guard.index('if (wait_us) *wait_us'))
                self.assertLess(guard.index('if (wait_us) *wait_us'), guard.index('owner_.owner_' if kind == 'Status' else 'owner_.transport_owner_'))

    def test_connected_receive_polls_and_retry_deferrals_are_sampled(self):
        for board in BOARDS:
            text = (ROOT/'Module'/board/'src/OfeDisplayWifi.h').read_text()
            poll = text.split('  bool poll(jbc_rs485::Frame& frame)', 1)[1].split('  static void workerHook(', 1)[0]
            self.assertIn('if (connected_) displayTransportDiagnostics().pollWifi(received_us,millis());', poll)
            self.assertLess(poll.index('recvfrom('), poll.index('pollWifi('))
            self.assertLess(poll.index('pollWifi('), poll.index('if (n<=0'))
            self.assertIn('serviceReplyRetry(millis())) { displayTransportDiagnostics().retryDeferred(); return false; }', poll)
            self.assertIn('else displayTransportDiagnostics().breakWifiSeries();', poll)
            reset = text.split('void resetSession(', 1)[1].split('  bool send(', 1)[0]
            self.assertIn('displayTransportDiagnostics().breakWifiSeries();', reset)

    def test_cli_is_on_demand_and_has_no_gui_lock(self):
        for board in BOARDS:
            text = (ROOT/'Module'/board/(board+'.ino')).read_text()
            cli = text.split('static void serial_cli_execute(char* command) {', 1)[1]
            gated = cli.split('const bool ui_diagnostic =', 1)[1].split('OfeDisplayGuiTask::DiagnosticLock', 1)[0]
            self.assertNotIn('busdiag', gated)
            self.assertIn('!strcmp(command, "busdiag")', cli)
            self.assertIn('!strcmp(command, "busdiag reset")', cli)
            self.assertIn('const auto wifi_state = display_wifi.diagnosticState();', text)
            self.assertIn('displayTransportDiagnostics().pollBus(micros(), millis(), wifi_state);', text)
            self.assertIn('status_guard(status_exchange, &mutex_wait_us)', text)
            self.assertIn('OfeDisplayTransportDiagnostics::DetailMutex, mutex_wait_us', text)
            helper = (ROOT/'Module'/board/'src/OfeDisplayTransportDiagnostics.h').read_text()
            for forbidden in ('Serial.', 'debug_printf(', 'malloc(', 'new ', 'delay(', 'vTaskDelay('):
                self.assertNotIn(forbidden, helper)

    def test_peak_context_is_captured_by_transport_without_session_secrets(self):
        for board in BOARDS:
            folder = ROOT/'Module'/board
            text = (folder/(board+'.ino')).read_text()
            handle = text.split('static void handle_frame(const Frame& req) {', 1)[1]
            self.assertLess(handle.index('noteCommand('), handle.index('status_guard('))
            self.assertIn('req.cmd, req.seq, req.src, req.dst, bus.lastRxWasNetwork(), millis()', handle)
            wifi = (folder/'src/OfeDisplayWifi.h').read_text()
            state = wifi.split('diagnosticState() {', 1)[1].split('  // The config snapshot', 1)[0]
            self.assertLess(state.index('portENTER_CRITICAL(&mux_)'), state.index('state.wifi=shared_.wifi'))
            self.assertLess(state.index('portEXIT_CRITICAL(&mux_)'), state.index('state.mode=active_config_.mode'))
            for secret in ('uid_', 'client_', 'active_config_.key', 'pending_.key', 'p.server'):
                self.assertNotIn(secret, state)
            self.assertIn('state.generation=diagnostic_session_generation_', state)
            reset = wifi.split('void resetSession(bool leave) {', 1)[1].split('  bool send(', 1)[0]
            self.assertIn('++diagnostic_session_generation_', reset)
            ready = wifi.split('*address_=assigned_addr; connected_=true;', 1)[1].split('setActive(true)', 1)[0]
            self.assertIn('++diagnostic_session_generation_', ready)


if __name__ == '__main__':
    unittest.main()
