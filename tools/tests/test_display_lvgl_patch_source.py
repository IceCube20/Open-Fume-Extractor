from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]


class DisplayLvglPatchTests(unittest.TestCase):
    def test_only_reviewed_lvgl_patches_are_accepted(self):
        paths = (
            "Module/DisplayModule_800x480/DisplayModule_800x480.ino",
            "Module/DisplayModule_P4_800x480/src/OfeP4FillSelector.h",
            "tools/boards/elecrow_p4_5inch/OfeP4FillSelector.h",
        )
        for path in paths:
            with self.subTest(path=path):
                source = (ROOT/path).read_text(encoding="utf-8-sig")
                guard = next(line for line in source.splitlines() if line.startswith("#if LVGL_VERSION_MAJOR !="))
                self.assertEqual(guard, "#if LVGL_VERSION_MAJOR != 9 || LVGL_VERSION_MINOR != 6 || (LVGL_VERSION_PATCH != 0 && LVGL_VERSION_PATCH != 1)")
                # Evaluate the actual numeric preprocessor predicate, not a
                # separately maintained compatibility implementation.
                predicate = guard[4:].replace("||", "or").replace("&&", "and")
                for version in ((9, 6, 0), (9, 6, 1), (9, 6, 2), (9, 5, 0), (9, 7, 0), (8, 6, 0), (10, 6, 0)):
                    values = dict(zip(("LVGL_VERSION_MAJOR", "LVGL_VERSION_MINOR", "LVGL_VERSION_PATCH"), version))
                    rejected = eval(predicate, {"__builtins__": {}}, values)
                    self.assertEqual(not rejected, version in ((9, 6, 0), (9, 6, 1)))
                self.assertIn("requires reviewed LVGL 9.6.0 or 9.6.1", source)

    def test_converted_bitmap_bounds_match_both_rgb_displays(self):
        copies = [(ROOT/"Module"/board/"src/OfeRgbFontCache.h").read_bytes()
                  for board in ("DisplayModule_800x480", "DisplayModule_P4_800x480")]
        self.assertEqual(*copies)
        source = copies[0].decode()
        bounds = source.split("    descriptor_.stride = LV_DRAW_BUF_STRIDE_ALIGN;", 1)[1].split("    font_ = *source_;", 1)[0]
        self.assertIn("#if LVGL_VERSION_MAJOR == 9 && LVGL_VERSION_MINOR == 6 && LVGL_VERSION_PATCH >= 1", bounds)
        self.assertIn("descriptor_.glyph_bitmap_len = static_cast<uint32_t>(offset);", bounds)
        self.assertIn("#endif", bounds)


if __name__ == "__main__":
    unittest.main()
