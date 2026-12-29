"""Check real decoder success paths, without building/flashing ESP firmware."""

import importlib.util
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location("lifecycle_runner", ROOT / "tools/tests/bus_diag_lifecycle_native/run.py")
RUNNER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(RUNNER)
MCUS = [ROOT / "OpenFumeExtractorMaster" / name / "src" for name in
        ("OpenFumeExtractorMCU_S3", "OpenFumeExtractorMCU_P4", "OpenFumeExtractorMCU_P4_POE")]


class OtaRecoveryHandshakeTests(unittest.TestCase):
    def test_policy_is_identical_on_all_mcus(self):
        for name in ("MasterScheduler.cpp", "MasterScheduler.h", "ModuleRegistry.h"):
            baseline = (MCUS[0] / name).read_bytes()
            for src in MCUS[1:]:
                self.assertEqual((src / name).read_bytes(), baseline, str(src / name))

    def test_info_alone_never_releases_recovery(self):
        for src in MCUS:
            source = (src / "MasterScheduler.cpp").read_text(encoding="utf-8-sig")
            info = RUNNER.method(source, "readInfo", "bool")
            self.assertNotIn("firmware_recovery_pending = false", info)
            self.assertGreater(info.index("firmware_recovery_info_received = true"), info.index("bindUidToAddress(response_uid, addr)"))
            confirm = RUNNER.method(source, "confirmFirmwareRecoveryStatus", "void")
            self.assertIn("!rec->firmware_recovery_info_received", confirm)
            self.assertIn("< 1000UL", confirm)
            kind = RUNNER.method(source, "requestDiagnosticsKind", "MasterScheduler::RequestDiagnosticsKind")
            self.assertIn("< 15000UL", kind)
            self.assertIn("firmware_recovery_info_received = false", kind)

    def test_scans_respect_settling_and_recovery_has_directed_priority(self):
        for src in MCUS:
            source = (src / "MasterScheduler.cpp").read_text(encoding="utf-8-sig")
            scan = RUNNER.method(source, "scanAddress", "void")
            self.assertLess(scan.index("< 1000UL) return"), scan.index("readInfo(addr)"))
            offline = RUNNER.method(source, "pollOfflineModules", "void")
            self.assertIn("pass == 0 && !rec.firmware_recovery_pending", offline)
            self.assertIn("OFFLINE_REPROBE_INTERVAL_MS", offline)
            self.assertIn("scanAddress(rec.addr);", offline)
            self.assertNotIn("CMD_DISCOVER", offline)
            self.assertNotIn("delay(", offline)
            self.assertNotIn("while (", offline)

    def test_only_validated_status_decoders_can_confirm(self):
        cases = (("readOutputStatus", "bool", "resp.len < 8"),
                 ("readIoStatus", "bool", "resp.len < 7"),
                 ("readJbcState", "bool", "resp.len < 29"),
                 ("readJbcUsbState", "bool", "resp.len < 19"),
                 ("processDisplayStatusResponse", "void", "resp.len < 1"),
                 ("sendDisplayStatus", "bool", "resp.len >= 1"))
        for src in MCUS:
            source = (src / "MasterScheduler.cpp").read_text(encoding="utf-8-sig")
            for name, kind, check in cases:
                body = RUNNER.method(source, name, kind)
                self.assertGreater(body.index("confirmFirmwareRecoveryStatus("), body.index(check), name)
                self.assertIn("STATUS_OK", body[:body.index("confirmFirmwareRecoveryStatus(")], name)
            usb = RUNNER.method(source, "readJbcUsbState", "bool")
            self.assertGreater(usb.index("confirmFirmwareRecoveryStatus("), usb.rindex("return false;"))
            for name, kind in (("request", "bool"), ("readCaps", "bool"),
                               ("fastPollJbc", "bool"), ("processTelemetryResponse", "bool")):
                self.assertNotIn("confirmFirmwareRecoveryStatus(", RUNNER.method(source, name, kind), name)


if __name__ == "__main__":
    unittest.main()
