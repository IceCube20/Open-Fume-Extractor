"""Regression tests for current bilingual documentation checks."""
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest

SPEC = importlib.util.spec_from_file_location("ofe_docs", Path(__file__).parents[1] / "check_documentation.py")
DOCS = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(DOCS)


class DocumentationTests(unittest.TestCase):
    def test_module_version(self):
        text = '#define OFE_MODULE_FW_MAJOR 1\n#define OFE_MODULE_FW_MINOR 4\n#define OFE_MODULE_FW_PATCH 91\n#define OFE_MODULE_FW_SUFFIX "RC"\n'
        self.assertEqual(DOCS.source_version(text), "1.4.91RC")

    def test_public_mcu_omits_developer(self):
        text = '#define MASTER_FW_MAJOR 2\n#define MASTER_FW_MINOR 2\n#define MASTER_FW_PATCH 1\n#define MASTER_FW_SUFFIX "RC-Developer"\n'
        self.assertEqual(DOCS.source_version(text, True), "2.2.1RC")

    def test_missing_macro_rejected(self):
        with self.assertRaises(ValueError):
            DOCS.source_version("#define OFE_MODULE_FW_MAJOR 1")

    def test_beta_preserved(self):
        text = '#define OFE_MODULE_FW_MAJOR 1\n#define OFE_MODULE_FW_MINOR 0\n#define OFE_MODULE_FW_PATCH 87\n#define OFE_MODULE_FW_SUFFIX "beta"'
        self.assertEqual(DOCS.source_version(text), "1.0.87beta")

    def test_reference_links_images_and_code(self):
        text = '[Guide][g]\n\n[g]: <a%20b.md#setup>\n\n![Photo](photo.png)\n\n[External](https://example.com)\n\n' + '~~~md\n[Not a link](absent.md)\n~~~\n'
        self.assertEqual(list(DOCS.links(text)), ["a%20b.md#setup", "photo.png", "https://example.com"])

    def test_unicode_and_duplicate_headings(self):
        self.assertEqual(DOCS.anchors("# Prüfung\n## One\n## One\n## One-1\n"),
                         {"prüfung", "one", "one-1", "one-1-1"})

    def test_existing_link_and_fragment(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            (root / "a b.md").write_text("# Prüfung\n", encoding="utf-8")
            page = root / "README.md"
            page.write_text("[Go](a%20b.md#pr%C3%BCfung)", encoding="utf-8")
            self.assertEqual(DOCS.link_errors(page, root, root), [])

    def test_missing_heading_rejected(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            page = root / "README.md"
            page.write_text("# A\n[Go](#absent)", encoding="utf-8")
            self.assertIn("missing heading", DOCS.link_errors(page, root, root)[0])

    def test_missing_file_rejected(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            page = root / "README.md"
            page.write_text("[Go](absent.md)", encoding="utf-8")
            self.assertIn("missing link", DOCS.link_errors(page, root, root)[0])

    def test_path_escape_rejected(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            page = root / "README.md"
            page.write_text("[Go](../other.md)", encoding="utf-8")
            self.assertIn("escapes project", DOCS.link_errors(page, root, root)[0])

    def test_release_artifact_fallback(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            public = root / "public"
            (public / "firmware").mkdir(parents=True)
            (public / "firmware/file.bin").write_bytes(b"fixture")
            page = root / "README.md"
            page.write_text("[Download](firmware/file.bin)", encoding="utf-8")
            self.assertEqual(DOCS.link_errors(page, root, public), [])

    def test_missing_language_pair_rejected(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            (root / "docs/de").mkdir(parents=True)
            (root / "docs/de/README.md").write_text("# Test", encoding="utf-8")
            errors = DOCS.pair_errors(root)
            self.assertTrue(any("missing counterpart" in item for item in errors))
            self.assertTrue(any(item.startswith("en:") for item in errors))

    def test_duplicate_catalogue_rejected(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            (root / "flasher").mkdir()
            (root / "flasher/firmware-catalog.json").write_text(json.dumps([{"id": "duplicate"}, {"id": "duplicate"}]))
            with self.assertRaisesRegex(ValueError, "inventory"):
                DOCS.version_rows(root, root)

    def test_real_project_versions_and_bounds(self):
        root = DOCS.ROOT
        published = root if (root / "flasher/firmware-catalog.json").exists() else root / "GitHub-Release"
        self.assertEqual(len(DOCS.version_rows(root, published)), 14)
        self.assertEqual(DOCS.fact_errors(root), [])
        self.assertEqual(DOCS.pair_errors(root), [])


if __name__ == "__main__":
    unittest.main()
