"""Test the P4 CPU rotation helper against actual old code; no firmware build/upload."""
import os
from pathlib import Path
import subprocess

from check_module_ota_native import block

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "tools/tests/build-checks/p4-rotation-native"


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    source = (ROOT/"Module/DisplayModule_P4_800x480/DisplayModule_P4_800x480.ino").read_text(
        encoding="utf-8-sig")
    reference = block(source, r"^static inline void IRAM_ATTR rotate_rgb565_180_inplace\(")
    (OUT/"p4_rotation_reference.inc.h").write_text(reference, encoding="utf-8")
    vc = Path("C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207")
    sdk = Path("C:/Program Files (x86)/Windows Kits/10")
    version = "10.0.26100.0"
    env = dict(os.environ)
    env["INCLUDE"] = ";".join(str(p) for p in (vc/"include", sdk/f"Include/{version}/ucrt",
                                             sdk/f"Include/{version}/shared", sdk/f"Include/{version}/um"))
    env["LIB"] = ";".join(str(p) for p in (vc/"lib/x64", sdk/f"Lib/{version}/ucrt/x64",
                                         sdk/f"Lib/{version}/um/x64"))
    exe = OUT/"p4-rotation.exe"
    subprocess.run([str(vc/"bin/Hostx64/x64/cl.exe"), "/nologo", "/EHsc", "/std:c++17", "/W4", "/O2",
                    "/I"+str(ROOT/"Module/DisplayModule_P4_800x480/src"), "/I"+str(OUT),
                    str(ROOT/"tools/tests/p4_rotation_native.cpp"), "/Fo"+str(OUT)+"/",
                    "/Fe"+str(exe)], env=env, check=True)
    subprocess.run([str(exe)], check=True, timeout=30)


if __name__ == "__main__":
    main()
