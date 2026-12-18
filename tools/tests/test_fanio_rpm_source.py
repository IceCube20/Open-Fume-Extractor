from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
MODULES = ("FanIoModule", "FanIoProModule")
MCUS = ("OpenFumeExtractorMCU_S3", "OpenFumeExtractorMCU_P4", "OpenFumeExtractorMCU_P4_POE")


class FanIoRpmTests(unittest.TestCase):
    maxDiff = 1500

    def test_same_persistent_layout_and_runtime_threshold(self):
        configs = []
        for module in MODULES:
            folder = ROOT/"Module"/module
            config = (folder/"src/FanIoHardwareConfig.h").read_bytes()
            configs.append(config)
            code = (folder/(module+".ino")).read_text(encoding="utf-8-sig")
            self.assertNotIn("FAN_LOW_RPM_FAULT_MIN_RPM", code)
            self.assertIn("fan_rpm < hw_config.fan_min_rpm", code)
            self.assertIn("hw_config.fan_min_rpm > 0", code)
            self.assertIn("fan_rpm_config=1\\nfan_min_rpm=%u", code)
            self.assertIn("if (req.len >= 14)", code)
            self.assertIn("if (req.len == 16) next.fan_min_rpm = get_u16_le(req.payload + 14);", code)
            self.assertIn("req.len != 7 && req.len != 9 && req.len != 14 && req.len != 16", code)
            self.assertIn("cfg.fan_min_rpm = 0;", config.decode())
            self.assertIn("old.version == 5", config.decode())
            self.assertIn("memcpy(&cfg, &old, offsetof(HardwareConfig, fan_min_rpm))", config.decode())
        self.assertEqual(configs[0], configs[1])

    def test_all_mcus_have_the_same_validated_optional_wire_extension(self):
        for filename in ("WebControls.inc.h", "WebStatus.inc.h"):
            copies = [(ROOT/"OpenFumeExtractorMaster"/m/"src"/filename).read_bytes() for m in MCUS]
            self.assertTrue(all(c == copies[0] for c in copies))
        control = (ROOT/"OpenFumeExtractorMaster"/MCUS[0]/"src/WebControls.inc.h").read_text()
        wire = control.split('} else if (kind == "fan") {', 1)[1].split('} else if (kind == "filter"', 1)[0]
        self.assertLess(wire.index("len = 14;"), wire.index('if (web.hasArg("min_rpm"))'))
        self.assertIn("!text.length() || !end || *end || min_rpm < 0 || min_rpm > 65535", wire)
        self.assertIn("put_u16_le(payload + 14, (uint16_t)min_rpm);", wire)
        self.assertIn("len = 16;", wire)
        status = (ROOT/"OpenFumeExtractorMaster"/MCUS[0]/"src/WebStatus.inc.h").read_text()
        self.assertIn("minRpmSupported:Number(fanIoDescriptorHeader(m,'fan_rpm_config','0'))===1", status)
        self.assertIn("Number.isInteger(d.fan.minRpm)", status)
        self.assertIn("Mindestdrehzahl (RPM, 0 = aus)", status)
        self.assertIn("Minimum speed (RPM, 0 = off)", status)
        self.assertIn("65535 RPM sein.", status)
        self.assertIn("65535 RPM.", status)
        self.assertNotIn("U/min", status)
        self.assertIn("...(d.fan.minRpmSupported?{min_rpm:d.fan.minRpm}:{})", status)
        self.assertIn("profile.schema<3&&f.minRpm===undefined?0:integer(f,'minRpm',0,65535)", status)


if __name__ == "__main__":
    unittest.main()
