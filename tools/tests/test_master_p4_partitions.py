import csv
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]


def layout(path):
    with path.open() as source:
        return {row[0].strip(): (row[1].strip(), row[2].strip(), int(row[3].strip(), 0), int(row[4].strip(), 0))
                for row in csv.reader(line for line in source if line.strip() and not line.lstrip().startswith('#'))}


class P4PartitionTests(unittest.TestCase):
    def test_layouts_have_two_five_mib_slots_and_keep_nvs(self):
        for mib in (16, 32):
            with self.subTest(flash=mib):
                parts = layout(ROOT/f'tools/boards/master_p4_{mib}mb.csv')
                self.assertEqual(parts['nvs'], ('data', 'nvs', 0x670000, 0x40000))
                self.assertEqual(parts['app0'][2], 0x10000)
                for name in ('app0', 'app1'):
                    self.assertEqual(parts[name][3], 5*1024*1024)
                    self.assertEqual(parts[name][2] % 0x10000, 0)
                regions = sorted((p[2], p[2]+p[3]) for p in parts.values())
                self.assertTrue(all(start >= previous_end for (_, previous_end), (start, _) in zip(regions, regions[1:])))
                self.assertEqual(regions[-1][1], mib*1024*1024)
                self.assertEqual(parts['otadata'], ('data', 'ota', 0xE000, 0x2000))
                self.assertEqual(parts['app1'][2], 0x6B0000)
                self.assertEqual(parts['spiffs'][2], 0xBB0000)


class S3PartitionTests(unittest.TestCase):
    def test_s3_five_mib_layout_fits_without_overlap(self):
        parts = layout(ROOT/'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/partitions.csv')
        self.assertEqual(parts, {
            'otadata': ('data', 'ota', 0xE000, 0x2000),
            'app0': ('app', 'ota_0', 0x10000, 0x500000),
            'app1': ('app', 'ota_1', 0x510000, 0x500000),
            'nvs': ('data', 'nvs', 0xA10000, 0x40000),
            'spiffs': ('data', 'spiffs', 0xA50000, 0x5A0000),
            'coredump': ('data', 'coredump', 0xFF0000, 0x10000),
        })
        regions = sorted((p[2], p[2]+p[3]) for p in parts.values())
        self.assertEqual(regions[-1][1], 16*1024*1024)
        self.assertTrue(all(start == previous_end for (_, previous_end), (start, _) in zip(regions, regions[1:])))
        for kind, _, offset, size in parts.values():
            self.assertGreater(size, 0)
            self.assertEqual(offset % (0x10000 if kind == 'app' else 0x1000), 0)
            self.assertEqual(size % 0x1000, 0)

    def test_optional_s3_alternative_matches_active_csv(self):
        sketch = ROOT/'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3'
        alternative = sketch/'partitions_16mb_large_nvs.csv'
        if not alternative.exists():
            self.skipTest('Optional legacy filename removed; active layout is checked separately')
        self.assertEqual((sketch/'partitions.csv').read_bytes(), alternative.read_bytes())

    def test_s3_build_scripts_use_the_real_five_mib_limit(self):
        for name in ('build_master_s3.ps1', 'build_community_release.ps1'):
            script = (ROOT/'tools'/name).read_text(encoding='utf-8-sig')
            self.assertIn('upload.maximum_size=5242880', script)
            self.assertNotIn('3342336', script)
        self.assertIn('.Length -gt 5242880', (ROOT/'tools/build_master_s3.ps1').read_text())


if __name__ == '__main__':
    unittest.main()
