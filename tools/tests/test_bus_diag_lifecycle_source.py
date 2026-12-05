from pathlib import Path
import unittest

ROOT=Path(__file__).resolve().parents[2]/'OpenFumeExtractorMaster'

class BusDiagLifecycle(unittest.TestCase):
    def test_explicit_prune_and_first_info_are_protected(self):
        for name in ('OpenFumeExtractorMCU_S3','OpenFumeExtractorMCU_P4','OpenFumeExtractorMCU_P4_POE'):
            src=ROOT/name/'src';cpp=(src/'MasterScheduler.cpp').read_text(encoding='utf-8-sig')
            info=cpp.split('bool MasterScheduler::readInfo(',1)[1].split('bool MasterScheduler::readCaps(',1)[0]
            self.assertLess(info.index('request(addr, CMD_INFO'),info.index('SchedulerBusLock bus_lock'))
            self.assertLess(info.index('SchedulerBusLock bus_lock'),info.index('bindUidToAddress'))
            self.assertIn('if (!rec->bus_diag_attached)',info)
            scan=cpp.split('void MasterScheduler::pollScanJob()',1)[1].split('void MasterScheduler::scanAddress(',1)[0]
            prune=scan.split('if (scan_job_prune_missing_)',1)[1]
            self.assertLess(prune.index('SchedulerBusLock bus_lock'),prune.index('pruneScanModules();'))
            self.assertLess(prune.index('if (!bus_lock.locked) return;'),prune.index('scan_job_active_ = false;'))
            self.assertIn('if (!rec.seen_in_scan) resetBusModuleDiag(rec.addr);',cpp)
            reset=cpp.split('bool MasterScheduler::resetBusModuleDiag(',1)[1].split('void MasterScheduler::pruneScanModules()',1)[0]
            self.assertIn('new (bus_module_diag_ + idx) BusModuleDiag();',reset)
            self.assertNotIn('resetStats',reset)
            web=(src/'WebDiagnostics.inc.h').read_text(encoding='utf-8-sig')
            self.assertIn('Requests since detection',web)
            self.assertIn('Errors since detection',web)

    def test_ota_restart_does_not_invent_misses_or_open_a_normal_poll_gap(self):
        for name in ('OpenFumeExtractorMCU_S3','OpenFumeExtractorMCU_P4','OpenFumeExtractorMCU_P4_POE'):
            cpp=(ROOT/name/'src/MasterScheduler.cpp').read_text(encoding='utf-8-sig')
            invalid=cpp.split('void MasterScheduler::invalidateModuleAfterFirmwareUpdate(',1)[1].split('bool MasterScheduler::moduleFwBegin(',1)[0]
            self.assertIn('rec->consecutive_timeouts = 0;',invalid)
            self.assertNotIn('consecutive_timeouts = 5',invalid)
            end=cpp.split('bool MasterScheduler::moduleFwEnd(',1)[1].split('bool MasterScheduler::moduleFwAbort(',1)[0]
            self.assertLess(end.index('invalidateModuleAfterFirmwareUpdate(addr);'),end.index('module_fw_active_ = false;'))

if __name__=='__main__':unittest.main()
