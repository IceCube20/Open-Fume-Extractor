"""Keep counter relaxation authenticated, bounded, and limited to live data."""
from pathlib import Path
import unittest

ROOT=Path(__file__).resolve().parents[2]
SRC=ROOT/'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'
NAMES=('DisplayModule_320x480','DisplayModule_800x480',
       'DisplayModule_ST7796_320x480','DisplayModule_P4_800x480')


class WifiOrderSource(unittest.TestCase):
    def test_wire_and_retry_helpers_match_all_displays(self):
        canonical=(SRC/'bus/OfeDisplayTunnel.h').read_bytes()
        retry=(ROOT/'Module/DisplayModule_800x480/src/OfeDisplayReplyRetry.h').read_bytes()
        for name in NAMES:
            path=ROOT/'Module'/name/'src'
            self.assertEqual(canonical,(path/'OfeDisplayTunnel.h').read_bytes(),name)
            self.assertEqual(retry,(path/'OfeDisplayReplyRetry.h').read_bytes(),name)

    def test_display_retries_follow_session_checks_and_precede_network_receive(self):
        for name in NAMES:
            code=(ROOT/'Module'/name/'src/OfeDisplayWifi.h').read_text(encoding='utf-8-sig')
            poll=code.split('  bool poll(jbc_rs485::Frame& frame)',1)[1].split('  static void workerHook',1)[0]
            self.assertLess(poll.index('active_config_=next_config'),poll.index('serviceReplyRetry(millis())'))
            self.assertLess(poll.index('if (connected_ && (uint32_t)(millis()-seen_)>5000)'),poll.index('serviceReplyRetry(millis())'))
            self.assertLess(poll.index('serviceReplyRetry(millis())'),poll.index('recvfrom('))
            send=code.split('  bool send(uint8_t kind,',1)[1].split('  bool serviceReplyRetry(',1)[0]
            self.assertIn('if (sent && timed) timing_token_=0;',send)
            self.assertNotIn('delay(',send)
            reset=code.split('  void resetSession(',1)[1].split('  bool send(uint8_t kind,',1)[0]
            self.assertIn('rx_order_.reset(); reply_retry_.reset();',reset)

    def test_order_gate_follows_auth_and_frame_validation(self):
        master=(SRC/'MasterDisplayWifi.cpp').read_text(encoding='utf-8-sig')
        self.assertLess(master.index('!decode(raw,n,key,msg)'),master.index('rx_order.accepts('))
        self.assertLess(master.index('frame.src!=p->addr'),master.index('rx_order.accepts('))
        self.assertIn('if (msg.counter>p->rx) p->rx=msg.counter;',master)
        reset=master.split('void MasterDisplayWifi::resetPeerTiming(',1)[1].split('\n}',1)[0]
        self.assertIn('p.rx_order.reset();',reset)
        for name in NAMES:
            code=(ROOT/'Module'/name/'src/OfeDisplayWifi.h').read_text(encoding='utf-8-sig')
            self.assertLess(code.index('!decode(raw,n,active_config_.key,p)'),code.index('rx_order_.accepts('))
            self.assertLess(code.index('frame.src!=ADDR_MASTER'),code.index('rx_order_.accepts('))
            self.assertIn('if (p.counter>rx_) rx_=p.counter;',code)

    def test_no_blocking_retry_or_heap_queue(self):
        retry=(ROOT/'Module/DisplayModule_800x480/src/OfeDisplayReplyRetry.h').read_text()
        self.assertIn('MAX_RETRIES = 3',retry)
        self.assertIn('DELAY_MS = 4, TTL_MS = 100',retry)
        self.assertIn('jbc_rs485::Frame frame_;',retry)
        for token in ('malloc(', 'new ', 'delay(', 'while ('):
            self.assertNotIn(token,retry)


if __name__=='__main__':unittest.main()
