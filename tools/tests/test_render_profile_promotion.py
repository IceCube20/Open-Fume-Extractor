"""Focused source/promotion checks only. These tests do not compile firmware."""
import contextlib
import io
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/boards"))
import promote_render_profiles as promotion
import prepare_elecrow_p4 as p4_prepare


class RenderProfilePromotionTests(unittest.TestCase):
    def source(self, target, name=None):
        folder = promotion.FOLDERS[target]
        return (ROOT / "Module" / folder / (name or folder + ".ino")).read_text(encoding="utf-8-sig")

    def test_s3_defaults_and_orientation(self):
        header = self.source("s3", "OfeS3RenderExperiment.h")
        self.assertIn("constexpr uint8_t defaultMode = 8;", header)
        self.assertIn("constexpr uint8_t defaultTile = 40;", header)
        self.assertIn('case 8: return "TRIPLE_PARTIAL 180deg";', header)
        self.assertIn('case 4: return "TRIPLE_DIRECT 0deg";', header)
        self.assertIn("return mode >= 2 && mode <= 7 ? 0 : 2;", header)

    def test_p4_defaults(self):
        header = self.source("p4", "OfeP4RenderExperiment.h")
        self.assertIn("constexpr uint8_t defaultMode = 4;", header)
        self.assertIn('case 4: return "TRIPLE_DIRECT 0deg";', header)
        self.assertIn("return mode >= 2 && valid(mode) ? 0 : 2;", header)

    def test_production_keys_preserve_fallback(self):
        for target in promotion.FOLDERS:
            text = self.source(target)
            prefix = "ofe_" + target + "_render::"
            self.assertIn('render_nvs_key[] = "render_profile";', text)
            self.assertNotIn('render_nvs_key[] = "render_mode";', text)
            self.assertIn("selection.getUChar(render_nvs_key, " + prefix + "defaultMode)", text)
            self.assertIn(prefix + "bootMode(stored)", text)
            self.assertIn("render_store(" + prefix + "trial(render_mode))", text)
            self.assertIn("if (!lvgl_ready || !native_presented) native_render_fail", text)
        self.assertIn('tile_nvs_key[] = "render_tile";', self.source("s3"))
        self.assertIn("selection.getUChar(tile_nvs_key, ofe_s3_render::defaultTile)", self.source("s3"))

    def test_reference_is_not_changed_to_default(self):
        for target in promotion.FOLDERS:
            header = self.source(target, "Ofe" + target.upper() + "RenderExperiment.h")
            self.assertIn("constexpr uint8_t reference = 0;", header)
            self.assertIn('!strcmp(arg, "reset")', header)
            self.assertIn("mode = reference; return true;", header)

    def test_versions_and_diagnostics(self):
        for target, patch in (("s3", 88), ("p4", 48)):
            self.assertIn(f"#define OFE_MODULE_FW_PATCH {patch}\n", self.source(target))
            self.assertIn("-DOFE_RGB_RENDER_DIAGNOSTICS=0", self.source(target, "build_opt.h"))
            self.assertIn("WIDGET_POOL_KIB=512", self.source(target, "build_opt.h"))

    def test_legacy_generation_cannot_replace_native_profile(self):
        with self.assertRaisesRegex(ValueError, "maintained independently"):
            p4_prepare.generated_files()

    def test_reviewed_p4_manifest(self):
        with contextlib.redirect_stdout(io.StringIO()) as output:
            p4_prepare.check_render_profile()
        self.assertIn("PASS:", output.getvalue())

    def test_promotion_changes_only_explicit_defaults_and_version(self):
        for target in promotion.FOLDERS:
            with tempfile.TemporaryDirectory() as directory:
                incoming = Path(directory)
                for name in promotion.FILES[target]:
                    path = incoming / name
                    path.parent.mkdir(parents=True, exist_ok=True)
                    path.write_text("constexpr uint8_t reference = 0;\n" if name.endswith("RenderExperiment.h") else "unchanged\n")
                number = 77 if target == "s3" else 34
                sketch = promotion.FOLDERS[target] + ".ino"
                text = (f"#define OFE_MODULE_FW_PATCH {number}\n"
                        'render_nvs_key[] = "render_mode";\n'
                        "selection.getUChar(render_nvs_key, 0)\n")
                if target == "s3":
                    text += 'tile_nvs_key[] = "tile_lines";\nselection.getUChar(tile_nvs_key, 0)\n'
                (incoming / sketch).write_text(text)
                output = promotion.promoted_files(target, incoming)
                self.assertIn('"render_profile"', output[sketch])
                self.assertEqual("unchanged\n", output["src/OfeRgbFrameSync.h"])


if __name__ == "__main__":
    unittest.main()
