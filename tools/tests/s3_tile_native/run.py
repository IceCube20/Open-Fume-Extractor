"""Exercise actual S3 render persistence and SRAM reservation, not ESP firmware."""

import os
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[3]
HERE = Path(__file__).resolve().parent
OUT = ROOT / "tools/tests/build-checks/s3-tile-native"


def function(source, name):
    match = re.search(r"^static (?:void|bool) " + name + r"\([^\n]*\) \{", source, re.M)
    end = source.index("{", match.start()) + 1
    depth = 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[match.start():end]


def main():
    src = ROOT / "Module/DisplayModule_800x480"
    source = (src / "DisplayModule_800x480.ino").read_text(encoding="utf-8-sig")
    early = function(source, "reserve_lvgl_draw_buffer_early")
    assert "if (render_hybrid()) return;" not in early
    assert "lines_try[i] >= tile_requested" in early
    assert 'native_render_fail("no SRAM tile within runtime reserve")' in source
    assert "if (!lvgl_ready || !native_presented) native_render_fail" in source
    assert "if ((render_triple() || render_hybrid()) && !render_sync_drain()) native_render_fail" in source
    assert "render_store(ofe_s3_render::trial(render_mode))" in source
    assert "if (tile_requested && draw_buf_lines_try[i] > tile_requested) continue;" in source
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / "render-methods.inc.h").write_text("\n".join(function(source, name) for name in
        ("render_store", "render_load_at_boot", "reserve_lvgl_draw_buffer_early", "serial_cli_render")), encoding="utf-8")
    vc = Path("C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207")
    sdk = Path("C:/Program Files (x86)/Windows Kits/10")
    version = "10.0.26100.0"
    env = dict(os.environ)
    env["INCLUDE"] = ";".join(str(p) for p in (vc / "include", sdk / f"Include/{version}/ucrt",
                                                  sdk / f"Include/{version}/shared", sdk / f"Include/{version}/um"))
    env["LIB"] = ";".join(str(p) for p in (vc / "lib/x64", sdk / f"Lib/{version}/ucrt/x64",
                                              sdk / f"Lib/{version}/um/x64"))
    exe = OUT / "test.exe"
    subprocess.run([str(vc / "bin/Hostx64/x64/cl.exe"), "/nologo", "/EHsc", "/std:c++17", "/W4", "/O2",
                    "/I" + str(HERE / "stubs"), "/I" + str(src), "/I" + str(OUT),
                    str(HERE / "test.cpp"), "/Fo" + str(OUT) + "/", "/Fe" + str(exe)], env=env, check=True)
    subprocess.run([str(exe)], check=True)


if __name__ == "__main__":
    main()
