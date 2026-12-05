"""Compile actual canonical USB transport functions and lifetime helpers with fake USB/RTOS.

MSVC host tests only. No firmware build, SDK modification, or hardware access.
"""
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def main():
    out = ROOT / "tools/tests/build-checks/jbc-usb-native"
    out.mkdir(parents=True, exist_ok=True)
    sketch = ROOT / "Module/JbcUsbModule"
    source = (sketch / "JbcUsbModule.ino").read_text(encoding="utf-8")
    start = source.index("static const uint16_t SILABS_VID")
    end = source.index("// JBC USB protocol core", start)
    (out / "generated_transport.inc.h").write_text(source[start:end], encoding="utf-8")
    vc = Path("C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207")
    sdk = Path("C:/Program Files (x86)/Windows Kits/10")
    ver = "10.0.26100.0"
    env = dict(os.environ)
    env["INCLUDE"] = ";".join(str(p) for p in (vc/"include", sdk/f"Include/{ver}/ucrt", sdk/f"Include/{ver}/shared", sdk/f"Include/{ver}/um"))
    env["LIB"] = ";".join(str(p) for p in (vc/"lib/x64", sdk/f"Lib/{ver}/ucrt/x64", sdk/f"Lib/{ver}/um/x64"))
    exe = out / "test_usb.exe"
    subprocess.run([str(vc/"bin/Hostx64/x64/cl.exe"), "/nologo", "/EHsc", "/std:c++17", "/utf-8", "/W4", "/O2",
                    "/I"+str(ROOT/"tools/tests/jbc_usb_native/stubs"), "/I"+str(sketch), "/I"+str(out),
                    str(ROOT/"tools/tests/jbc_usb_native/test_usb.cpp"), "/Fo"+str(out)+"/", "/Fe"+str(exe)], env=env, check=True)
    cases = ("normal", "async-normal", "ota-active", "ota-during-control", "ota-during-bulk", "submission-fail", "control-late", "control-in-late", "bulk-late", "cancel-fail",
             "cancel-completes", "rx-close", "rx-resubmit", "rx-close-race", "poll-drain", "free-fail", "close-fail", "wait-wrap",
             "startup-first", "startup-second", "startup-install", "startup-register", "startup-power",
             "startup-queue", "startup-stream", "startup-mutex", "startup-uninstall", "startup-deregister",
             "startup-drain", "startup-drain-stuck")
    for case in cases:
        subprocess.run([str(exe), case], check=True)


if __name__ == "__main__":
    main()
