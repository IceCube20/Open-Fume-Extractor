"""Exercise the packaging guard without compiling firmware or contacting a board."""
import hashlib
from pathlib import Path
import sys
import unittest

from esptool.bin_image import ESP32P4FirmwareImage, ELFSection, LoadFirmwareImage

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/boards"))
from protect_p4_release_images import protect_image, protect_merged


def fixture():
    image = ESP32P4FirmwareImage()
    image.entrypoint = 0x4ff00000
    image.segments = [ELFSection(b".iram0.text", 0x4ff00000, bytes(range(128)), 0)]
    return image.save(None)


class P4ReleasePackagingTests(unittest.TestCase):
    def test_only_revisions_and_digest_change(self):
        old = fixture()
        new = protect_image(old)
        self.assertEqual(len(old), len(new))
        self.assertEqual(old[:15], new[:15])
        self.assertEqual(old[19:-32], new[19:-32])
        self.assertEqual(new[-32:], hashlib.sha256(new[:-32]).digest())
        parsed = LoadFirmwareImage("esp32p4", new)
        self.assertEqual((parsed.min_rev_full, parsed.max_rev_full), (1, 199))
        self.assertEqual(parsed.segments[0].data, bytes(range(128)))

    def test_idempotent(self):
        new = protect_image(fixture())
        self.assertEqual(new, protect_image(new))

    def test_bad_digest_rejected(self):
        old = bytearray(fixture())
        old[-1] ^= 1
        with self.assertRaisesRegex(ValueError, "digest"):
            protect_image(bytes(old))

    def test_appended_package_rejected(self):
        with self.assertRaises(ValueError):
            protect_image(fixture() + b"OFE_FW_AUTH:v1;not-a-raw-image;")

    def test_reversed_revision_range_rejected(self):
        with self.assertRaises(ValueError):
            protect_image(fixture(), 301, 199)

    def test_wrong_chip_rejected(self):
        old = bytearray(fixture())
        old[12] = 9
        old[-32:] = hashlib.sha256(old[:-32]).digest()
        with self.assertRaisesRegex(ValueError, "ESP32-P4"):
            protect_image(bytes(old))

    def test_bad_segment_checksum_rejected_even_with_valid_digest(self):
        old = bytearray(fixture())
        old[-33] ^= 1
        old[-32:] = hashlib.sha256(old[:-32]).digest()
        with self.assertRaisesRegex(ValueError, "segment checksum"):
            protect_image(bytes(old))

    def test_truncated_image_rejected(self):
        with self.assertRaisesRegex(ValueError, "ESP32-P4"):
            protect_image(b"\xe9")

    def test_merged_partition_and_unused_flash_unchanged(self):
        app, boot = fixture(), fixture()
        merged = b"\xff" * 0x2000 + boot + b"\xff" * (0xe000 - len(boot)) + app + b"sentinel"
        new = protect_merged(merged, boot, protect_image(boot), app, protect_image(app))
        self.assertEqual(merged[:0x2000], new[:0x2000])
        self.assertEqual(merged[0x2000 + len(boot):0x10000], new[0x2000 + len(boot):0x10000])
        self.assertEqual(merged[-8:], new[-8:])

    def test_mismatching_merged_rejected(self):
        app, boot = fixture(), fixture()
        with self.assertRaisesRegex(ValueError, "bootloader"):
            protect_merged(b"\xff" * 0x20000, boot, boot, app, app)


if __name__ == "__main__":
    unittest.main()
