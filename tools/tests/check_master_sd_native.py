"""Compile the real adapter/header against narrow SDK fakes; never stage firmware."""
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src"
TEST = ROOT / "tools/tests/sd_native"
OUT = ROOT / "tools/tests/build-checks/sd-native"


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    vc = Path("C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207")
    kit = Path("C:/Program Files (x86)/Windows Kits/10")
    ver = "10.0.26100.0"
    env = dict(os.environ)
    env["INCLUDE"] = ";".join(str(p) for p in (vc / "include", kit / f"Include/{ver}/ucrt", kit / f"Include/{ver}/shared", kit / f"Include/{ver}/um"))
    env["LIB"] = ";".join(str(p) for p in (vc / "lib/x64", kit / f"Lib/{ver}/ucrt/x64", kit / f"Lib/{ver}/um/x64"))
    cl = str(vc / "bin/Hostx64/x64/cl.exe")
    for name, flags in (
        ("pre3", ["/DOFE_MASTER_P4_WAVESHARE=1"]),
        ("poe", ["/DOFE_MASTER_P4_WAVESHARE_POE=1"]),
        ("no-label", ["/DFF_USE_LABEL=0"]),
    ):
        exe = OUT / (name + ".exe")
        subprocess.run([cl, "/nologo", "/std:c++17", "/EHsc", "/W4", "/WX", "/DCONFIG_IDF_TARGET_ESP32P4=1",
                        *flags, "/I" + str(TEST / "sdk_fakes"), "/I" + str(SRC),
                        str(SRC / "MasterSdStorage.cpp"), str(TEST / "test_master_sd.cpp"),
                        "/Fo" + str(OUT) + "/", "/Fe" + str(exe)], cwd=OUT, env=env, check=True)
        subprocess.run([str(exe)], check=True)
    # Non-P4 builds must compile an empty translation unit without P4 headers.
    subprocess.run([cl, "/nologo", "/c", "/std:c++17", "/I" + str(TEST / "sdk_fakes"),
                    str(SRC / "MasterSdStorage.cpp"), "/Fo" + str(OUT / "s3.obj")], cwd=OUT, env=env, check=True)


if __name__ == "__main__":
    main()
