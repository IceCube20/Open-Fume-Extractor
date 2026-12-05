from pathlib import Path
import unittest

ROOT=Path(__file__).resolve().parents[2]
MCU=ROOT/'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'

class UidDiscoveryIntegration(unittest.TestCase):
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
            self.assertIn('bus.uidDiscoveryAcknowledged()',source)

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

if __name__=='__main__':unittest.main()
