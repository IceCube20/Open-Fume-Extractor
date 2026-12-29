from pathlib import Path
import unittest

ROOT=Path(__file__).resolve().parents[2]
MCU=ROOT/'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'

class UidDiscoveryIntegration(unittest.TestCase):
    def test_all_mcu_protocol_copies_match(self):
        for variant in ('OpenFumeExtractorMCU_P4','OpenFumeExtractorMCU_P4_POE'):
            src=ROOT/'OpenFumeExtractorMaster'/variant/'src'
            for name in ('bus/Rs485PeripheralBus.h','bus/Rs485PeripheralBus.cpp','UidDiscoverySearch.h'):
                self.assertEqual((src/name).read_bytes(),(MCU/name).read_bytes(),(variant,name))

    def test_bus_copies_and_peripheral_opt_in(self):
        for folder in (ROOT/'Module').iterdir():
            ino=folder/(folder.name+'.ino')
            if not ino.exists():continue
            header=folder/'src/Rs485PeripheralBus.h'
            if not header.exists():continue
            for name in ('Rs485PeripheralBus.h','Rs485PeripheralBus.cpp'):
                self.assertEqual((folder/'src'/name).read_text(encoding='utf-8-sig'),
                                 (MCU/'bus'/name).read_text(encoding='utf-8-sig'),folder.name)
            source=ino.read_text(encoding='utf-8-sig')
            setup=source.split('void setup() {',1)[1]
            self.assertIn('bus.enableUidDiscovery(module_uid());',setup)
            self.assertTrue('#include "src/NodeDiscoveryPolicy.h"' in source,folder.name)
            for forbidden in ('join_announce','announce_join','join_delay_ms','NodeBootJoin'):
                self.assertFalse(forbidden in source,(folder.name,forbidden))
            policy=(folder/'src/NodeDiscoveryPolicy.h').read_bytes()
            self.assertEqual(policy,(ROOT/'Module/JbcBusModule/src/NodeDiscoveryPolicy.h').read_bytes(),folder.name)

    def test_mcu_search_is_bounded_and_legacy_scan_retained(self):
        for name in ('OpenFumeExtractorMCU_S3','OpenFumeExtractorMCU_P4','OpenFumeExtractorMCU_P4_POE'):
            src=ROOT/'OpenFumeExtractorMaster'/name/'src'
            cpp=(src/'MasterScheduler.cpp').read_text(encoding='utf-8-sig')
            hotplug=cpp.split('void MasterScheduler::pollHotplugDiscovery()',1)[1].split('void MasterScheduler::pollOfflineModules()',1)[0]
            self.assertNotIn('req.cmd = CMD_DISCOVER_MODULES;',hotplug)
            self.assertIn('rec.uid, seq_++',hotplug)
            self.assertIn('now + 50',hotplug)
            self.assertIn('startScanJob(false, false, true)',hotplug)
            self.assertIn('for (uint8_t round = 0; round < 8; ++round)',cpp)
            self.assertIn('link_.lastRxWasNetwork() || !uid_discovery_.observe(resp)',cpp)
            state=(src/'UidDiscoverySearch.h').read_text()
            self.assertIn('QUERY_LIMIT = 256',state)
            self.assertIn('Prefix stack_[65]',state)
            self.assertNotIn('malloc',state)
            self.assertNotIn('new ',state)

    def test_short_join_slots_keep_legacy_sweeps_infrequent(self):
        for name in ('OpenFumeExtractorMCU_S3','OpenFumeExtractorMCU_P4','OpenFumeExtractorMCU_P4_POE'):
            src=ROOT/'OpenFumeExtractorMaster'/name/'src'
            cpp=(src/'MasterScheduler.cpp').read_text(encoding='utf-8-sig')
            hotplug=cpp.split('void MasterScheduler::pollHotplugDiscovery()',1)[1].split('void MasterScheduler::pollOfflineModules()',1)[0]
            self.assertTrue('uid_discovery_.begin(esp_random(), true)' in hotplug,name)
            self.assertTrue('reserveJoinWindow();' in hotplug,name)
            notice=cpp.split('void MasterScheduler::noticeDiscoveryResponse(',1)[1].split('bool MasterScheduler::initBusDiagnostics()',1)[0]
            self.assertLess(notice.index('millis() - hotplug_discovery_window_until_ms_'),notice.index('uid_discovery_.observe(resp)'),name)
            self.assertTrue('HOTPLUG_JOIN_INTERVAL_MS' in hotplug,name)
            self.assertTrue('last_legacy_hotplug_scan_ms_) >= HOTPLUG_DISCOVERY_INTERVAL_MS' in hotplug,name)
            state=(src/'UidDiscoverySearch.h').read_text()
            self.assertTrue('!short_windows_ && current_.attempt == 0' in state,name)
            bus=(src/'bus/Rs485PeripheralBus.cpp').read_text(encoding='utf-8-sig')
            self.assertTrue('discovery_pending_ = legacy_discovery_pending_ = false' in bus,name)
            self.assertTrue('discovery_reply_lifetime_ms_' in bus,name)
            self.assertTrue('uidDiscoveryResponse(frame) || legacyDiscoveryResponse(frame)' in bus,name)

if __name__=='__main__':unittest.main()
