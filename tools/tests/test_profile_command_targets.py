"""Keep command-target metadata separate from actual profile readback."""
from pathlib import Path
import unittest

from display_ui_invariants import function

ROOT = Path(__file__).resolve().parents[2]
MCU = ROOT / "OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src"


class ProfileCommandTargetsTests(unittest.TestCase):
    def test_shared_wire_contract(self):
        expected = (MCU / "ProfileCommandTargets.h").read_bytes()
        for module in ("UniversalRs232Module", "ModbusRtuModule"):
            self.assertEqual(expected, (ROOT / "Module" / module / "src/ProfileCommandTargets.h").read_bytes())
        self.assertIn(b"BANK_ENTITY = 98", expected)
        self.assertIn(b"CHANNELS = 32", expected)

    def test_modules_emit_metadata_before_readback(self):
        for module in ("UniversalRs232Module", "ModbusRtuModule"):
            source = (ROOT / "Module" / module / (module + ".ino")).read_text(encoding="utf-8")
            get = function(source, "handle_entity_get")
            self.assertLess(get.index("append_profile_command_targets"), get.index("append_profile_entity_value"))
            encoder = function(source, "append_profile_command_targets")
            for guard in ("profile_entity_readable(e)", "!profile_entity_writable(e)", "!e.command_shadow_valid"):
                self.assertIn(guard, encoder)
            self.assertIn("if (!profile_entity_readable(e)) return false;", function(source, "append_profile_entity_value"))

    def test_mcu_cache_lifecycle_and_api(self):
        scheduler = (MCU / "MasterScheduler.cpp").read_text(encoding="utf-8")
        merge = function(scheduler, "universal_merge_entity_response")
        self.assertLess(merge.index("universal_command_targets.observe"), merge.index("remember_universal_entity_state"))
        members = scheduler.replace("void MasterScheduler::", "static void ").replace("bool MasterScheduler::", "static bool ")
        for name in ("finishUniversalDescriptorRefresh", "refreshUniversalDescriptor"):
            self.assertIn("universal_command_targets.reset()", function(members, name))
        self.assertIn("universal_command_targets.reset()", (MCU / "ModulePowerSaveState.h").read_text(encoding="utf-8"))
        status = (MCU / "WebStatus.inc.h").read_text(encoding="utf-8")
        for field in ("universal_command_targets_supported", "universal_command_known_mask", "universal_command_on_mask"):
            self.assertIn(field, status)

    def test_generated_mcus_match(self):
        for profile in ("OpenFumeExtractorMCU_P4", "OpenFumeExtractorMCU_P4_POE"):
            folder = ROOT / "OpenFumeExtractorMaster" / profile / "src"
            for name in ("ProfileCommandTargets.h", "WebStatus.inc.h", "ModuleRegistry.h", "MasterScheduler.cpp", "ModulePowerSaveState.h"):
                self.assertEqual((MCU / name).read_bytes(), (folder / name).read_bytes(), profile + "/" + name)


if __name__ == "__main__":
    unittest.main()
