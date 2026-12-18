"""Network enqueue failures stay distinct from unanswered WLAN requests."""
from pathlib import Path
import shutil
import subprocess
import unittest

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT/'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'


class WifiSendSource(unittest.TestCase):
    def test_only_accepted_network_sends_arm_async_slot(self):
        code = (SRC/'MasterScheduler.cpp').read_text(encoding='utf-8-sig')
        start = code.split('bool MasterScheduler::startAsyncDisplayRequest(', 1)[1].split('void MasterScheduler::recordRequestTimeout(', 1)[0]
        self.assertIn('if (!link_.trySendNetwork(req))', start)
        self.assertNotIn('link_.send(req)', start)
        self.assertLess(start.index('return false;', start.index('if (!link_.trySendNetwork(req))')), start.index('busDiagRecordTx(req)'))
        self.assertLess(start.index('trySendNetwork(req)'), start.index('rec->display_async_pending = true'))
        self.assertIn('"WLAN send not queued"', start)

    def test_failed_network_send_never_touches_uart(self):
        code = (SRC/'bus/Rs485PeripheralBus.cpp').read_text(encoding='utf-8-sig')
        start = code.split('bool Link::trySendNetwork(', 1)[1].split('void Link::sendPhysical(', 1)[0]
        self.assertIn('send_route_(context_, frame)', start)
        self.assertNotIn('sendPhysical(frame)', start)
        self.assertIn('frame.len > MAX_PAYLOAD', start)

    def test_failures_preserved_independently_of_timing_reset(self):
        code = (SRC/'MasterDisplayWifi.cpp').read_text(encoding='utf-8-sig')
        self.assertIn('const int error=errno;', code)
        self.assertIn('send_failures_[p.addr-0x40].note(', code)
        reset = code.split('void MasterDisplayWifi::resetTiming()', 1)[1].split('void MasterDisplayWifi::setTimingEnabled', 1)[0]
        self.assertNotIn('send_failures_', reset)
        diagnostics = (SRC/'WebDiagnostics.inc.h').read_text(encoding='utf-8-sig')
        self.assertIn('master_display_wifi.sendFailures(addr)', diagnostics)
        self.assertIn('body+=diagWifiSendHtml(m,d.developer_mode===true)', diagnostics)

    def test_real_ui_reports_zero_and_failure_in_both_languages(self):
        node = shutil.which('node')
        if not node:
            self.skipTest('Node unavailable')
        code = (SRC/'WebDiagnostics.inc.h').read_text(encoding='utf-8-sig')
        function = code[code.index('function diagWifiSendHtml('):code.index('function diagWifiTimingHtml(')]
        script = "const assert=require('node:assert/strict');let UI_DE=true;function u(de,en){return UI_DE?de:en}function fmtAge(ms){return ms+' ms'}\n"+function+r'''
const m={transport:'wifi',wifi_tx:{failed:0}};
assert.equal(diagWifiSendHtml(m,false),'');
assert.equal(diagWifiSendHtml({...m,transport:'rs485'},true),'');
assert.match(diagWifiSendHtml(m,true),/WLAN-Sendefehler seit MCU-Start: 0/);
m.wifi_tx={failed:3,errno:12,command:0x53,sequence:37,age_ms:20};
let html=diagWifiSendHtml(m,true);
assert.match(html,/errno 12/);assert.match(html,/CMD 0x53/);assert.match(html,/SEQ 0x25/);
UI_DE=false;assert.match(diagWifiSendHtml(m,true),/WiFi send failures since MCU start: 3/);
assert.equal(diagWifiSendHtml({transport:'wifi'},true),'');
'''
        subprocess.run([node, '-e', script], check=True, capture_output=True, timeout=15)


if __name__ == '__main__':
    unittest.main()
