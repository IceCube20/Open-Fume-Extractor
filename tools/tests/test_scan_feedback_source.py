"""Scan completion travels from the owner loop through the snapshot to the UI."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2] / 'OpenFumeExtractorMaster'


class ScanFeedbackTests(unittest.TestCase):
    def test_completion_is_copied_and_returned_to_the_status_page(self):
        for board in ('OpenFumeExtractorMCU_S3', 'OpenFumeExtractorMCU_P4', 'OpenFumeExtractorMCU_P4_POE'):
            src = ROOT / board / 'src'
            scheduler = (src / 'MasterScheduler.h').read_text(encoding='utf-8-sig')
            for field in ('scan_job_active_', 'scan_job_id_', 'scan_job_completed_id_'):
                self.assertIn('OFE_COPY_READ_FIELD(' + field + ');', scheduler)
            queue = (src / 'MasterCommandQueue.inc.h').read_text(encoding='utf-8-sig')
            self.assertIn('r.dw1 = scheduler.scanJobId();', queue)
            self.assertIn('if (ok && scan_id) *scan_id = r.dw1;', queue)
            controls = (src / 'WebControls.inc.h').read_text(encoding='utf-8-sig')
            self.assertIn('master_cmd_request_scan(address_bus, prune_missing, &scan_id)', controls)
            status = (src / 'WebStatus.inc.h').read_text(encoding='utf-8-sig')
            self.assertIn('master_read_scheduler().scanJobCompletedId()', status)
            self.assertIn('\nscanUpdateStatus(d);', status)


if __name__ == '__main__':
    unittest.main()
