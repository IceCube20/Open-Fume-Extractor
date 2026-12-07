"""Preserve input targets and reject stale status snapshots in the MCU table."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / 'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'


class ModuleListInteractionTests(unittest.TestCase):
    def test_uid_keyed_table_without_repeated_innerhtml_replacement(self):
        source = (SRC / 'WebStatus.inc.h').read_text(encoding='utf-8-sig')
        self.assertIn('data-module-uid="${m.uid}"', source)
        self.assertIn('moduleListSyncNode(current,row)', source)
        self.assertIn('renderModuleList(rows,moduleListRevision)', source)
        self.assertNotIn("document.getElementById('mt').innerHTML=", source)

    def test_snapshot_revision_is_captured_before_fetch(self):
        source = (SRC / 'WebStatus.inc.h').read_text(encoding='utf-8-sig')
        start = source.index('async function load(force=false)')
        self.assertLess(source.index('const moduleListRevision=moduleControlRevision', start),
                        source.index("fetch('/state?", start))
        self.assertIn('revision!==moduleControlRevision', source)
        self.assertEqual(source.count('++moduleControlRevision'), 2)

    def test_controls_have_independent_uid_locks_and_cancel_safe_pointer_guard(self):
        source = (SRC / 'WebStatus.inc.h').read_text(encoding='utf-8-sig')
        self.assertIn("kind+':'+el.dataset.uid", source)
        self.assertIn("moduleControlBegin('warning',el)", source)
        self.assertIn("moduleControlEnd('warning',el)", source)
        self.assertIn("moduleControlBegin('locate',el)", source)
        self.assertIn("moduleControlEnd('locate',el)", source)
        self.assertIn("window.addEventListener('pointercancel'", source)
        self.assertIn("window.addEventListener('blur'", source)


if __name__ == '__main__':
    unittest.main()
