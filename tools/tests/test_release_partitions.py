import hashlib
import importlib.util
from pathlib import Path
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location('release_partitions', ROOT/'tools/boards/verify_release_partitions.py')
check = importlib.util.module_from_spec(spec)
spec.loader.exec_module(check)


class ReleasePartitionTests(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.root = Path(self.directory.name)
        self.csv = ROOT/'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/partitions.csv'
        self.app = self.root/'app.bin'
        self.merged = self.root/'merged.bin'
        self.app.write_bytes(b'current app')

    def image(self, parts=None):
        parts = check.load_csv(self.csv) if parts is None else parts
        records = b''.join(check.RECORD.pack(0x50AA, kind, subtype, offset, size, name.encode(), flags)
            for name, (kind, subtype, offset, size, flags) in parts.items())
        table = records + check.MD5_MARKER + hashlib.md5(records, usedforsecurity=False).digest()
        merged = bytearray(b'\xff'*0x10000 + self.app.read_bytes())
        merged[0x8000:0x8000+len(table)] = table
        self.merged.write_bytes(merged)

    def test_current_s3_and_both_p4_layouts(self):
        for csv, flash in ((self.csv,16),
            (ROOT/'tools/boards/master_p4_16mb.csv',16),(ROOT/'tools/boards/master_p4_32mb.csv',32)):
            self.csv = csv
            self.image()
            self.assertEqual(check.verify(csv,self.app,self.merged,flash*1024**2),0x500000)

    def test_old_s3_layout_cannot_be_published_as_new_layout(self):
        parts = check.load_csv(self.csv)
        for name, offset, size in (('app0',0x10000,0x330000),('app1',0x340000,0x330000),
                                  ('nvs',0x670000,0x40000),('spiffs',0x6B0000,0x940000)):
            kind, subtype, _, _, flags = parts[name]
            parts[name] = (kind,subtype,offset,size,flags)
        self.image(parts)
        with self.assertRaisesRegex(ValueError,'differs from source CSV'):
            check.verify(self.csv,self.app,self.merged,16*1024**2)

    def test_checksum_corruption(self):
        self.image()
        image = bytearray(self.merged.read_bytes())
        image[0x8000 + 6*32 + 16] ^= 1
        self.merged.write_bytes(image)
        with self.assertRaisesRegex(ValueError,'checksum mismatch'):
            check.verify(self.csv,self.app,self.merged,16*1024**2)

    def test_app_contents_and_slot_limit(self):
        self.image()
        self.app.write_bytes(b'different app')
        with self.assertRaisesRegex(ValueError,'Merged application differs'):
            check.verify(self.csv,self.app,self.merged,16*1024**2)
        self.app.write_bytes(b'x'*(0x500000+1))
        with self.assertRaisesRegex(ValueError,'does not fit both OTA slots'):
            check.verify(self.csv,self.app,self.merged,16*1024**2)

    def test_flash_limit_and_invalid_table(self):
        self.image()
        with self.assertRaisesRegex(ValueError,'exceeds flash'):
            check.verify(self.csv,self.app,self.merged,8*1024**2)
        with self.assertRaisesRegex(ValueError,'Invalid partition table'):
            check.load_binary(b'\xff'*4096)
        with self.assertRaisesRegex(ValueError,'Truncated'):
            check.load_binary(b'\xaa\x50')

    def test_packager_checks_actual_layout_before_replacing_release(self):
        script = (ROOT/'tools/prepare_github_release.ps1').read_text(encoding='utf-8-sig')
        self.assertIn('verify_release_partitions.py',script)
        self.assertLess(script.index('verify_release_partitions.py'),script.index('Remove-Item -LiteralPath'))


if __name__ == '__main__':
    unittest.main()
