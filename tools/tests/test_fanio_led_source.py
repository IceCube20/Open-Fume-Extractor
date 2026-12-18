import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src"


class FanIoLedSourceTests(unittest.TestCase):
    def test_shared_configuration_and_driver(self):
        for name in ("FanIoHardwareConfig.h", "FanIoLedConfig.h", "FanIoVirtualLeds.h",
                     "FanIoLedRender.h", "FanIoLedWire.h", "FanIoLedTransport.h"):
            a = (ROOT / "Module/FanIoModule/src" / name).read_bytes()
            b = (ROOT / "Module/FanIoProModule/src" / name).read_bytes()
            self.assertEqual(a, b, name)

    def test_bulk_transport_and_disabled_default(self):
        config = (ROOT / "Module/FanIoModule/src/FanIoLedConfig.h").read_text()
        self.assertIn("cfg.pin=0xFF", config)
        for name in ("FanIoModule", "FanIoProModule"):
            code = (ROOT / "Module" / name / (name+".ino")).read_text()
            self.assertIn("dynamic_descriptor[12288]", code)
            self.assertIn("profile_slots=64", code)
            self.assertIn("LED_ENTITY_BANK;resp.payload[o++]=8", code)
            self.assertIn("role=indicator", code)
            self.assertIn("virtual_leds.allow(!fw_update_active", code)

    def test_editor_and_routing_share_the_existing_pin_map(self):
        status = (SRC / "WebStatus.inc.h").read_text(encoding="utf-8")
        self.assertIn("fanIoPinOptions(l.pin,true,'led_strip')", status)
        self.assertIn("take(l.pin,true,'LED')", status)
        self.assertIn("if(d.leds)", status)
        signals = (SRC / "WebAutomationSignals.h").read_text(encoding="utf-8")
        self.assertIn("Number(e.id)>=100&&Number(e.id)<132", signals)
        self.assertIn("addOutput('uni:'+addr+':switch:'+e.id", signals)

    def test_independent_dma_transport_and_effect_capability(self):
        driver = (ROOT / "Module/FanIoModule/src/FanIoVirtualLeds.h").read_text()
        transport = (ROOT / "Module/FanIoModule/src/FanIoLedTransport.h").read_text()
        self.assertNotIn("Adafruit_NeoPixel", driver)
        self.assertIn("spi_device_transmit", transport)
        self.assertIn("MALLOC_CAP_INTERNAL|MALLOC_CAP_DMA", transport)
        self.assertIn("SPI_DMA_CH_AUTO", transport)
        self.assertIn("memcmp(frame_,last_frame_", driver)
        for module in ("FanIoModule", "FanIoProModule"):
            code = (ROOT / "Module" / module / (module+".ino")).read_text()
            self.assertIn("led_effect_max=%u", code)
            self.assertIn("led_auto_white=1", code)

    def test_channel_brightness_contract(self):
        for module in ("FanIoModule", "FanIoProModule"):
            code = (ROOT / "Module" / module / (module+".ino")).read_text()
            self.assertIn("led_channel_brightness=1", code)
            self.assertIn("led_ch_brightness%u=%u", code)
            self.assertIn("action == 0x0A", code)
            config = (ROOT / "Module" / module / "src/FanIoHardwareConfig.h").read_text()
            self.assertIn("CONFIG_VERSION = 6", config)
            self.assertIn("sizeof(HardwareConfigV4)", config)
        status = (SRC / "WebStatus.inc.h").read_text(encoding="utf-8")
        self.assertIn("schema:3,module_type", status)
        self.assertIn("![1,2,3].includes(profile.schema)", status)
        self.assertIn("profile.schema===1&&v.brightness===undefined?100", status)
        self.assertIn("if(l.channelBrightness)", status)


if __name__ == "__main__":
    unittest.main()
