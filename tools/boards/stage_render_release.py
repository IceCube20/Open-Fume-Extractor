"""Stage selected RGB displays or MCUs, preserving other published firmware."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import ofe_firmware_sign as signing

TARGETS = (
    ("Display-800x480", "DisplayModule_800x480", "ofe.esp32.ofe800", "DISPLAY_800X480", "1.4.78RC", 9),
    ("Display-P4-800x480", "DisplayModule_P4_800x480", "ofep4.esp32.ofep4", "DISPLAY_P4_800X480", "1.0.35RC", 18),
)
MCU_TARGETS = (
    ("OpenFumeExtractor-Master", "OpenFumeExtractorMCU_S3", "esp32.esp32.esp32s3", "MASTER", "2.1.89RC", 9),
    ("OpenFumeExtractor-MCU-P4", "OpenFumeExtractorMCU_P4", "esp32.esp32.esp32p4", "MASTER", "2.1.89RC", 18),
    ("OpenFumeExtractor-MCU-P4-POE", "OpenFumeExtractorMCU_P4_POE", "ofemcu.esp32.ofemcu_p4_poe", "MASTER", "2.1.89RC", 18),
)
PUBLIC_FILES = (
    "tools/boards/prepare_elecrow_p4.py", "tools/boards/rgb_rendering_promotion.py",
    "tools/boards/promote_render_profiles.py", "tools/boards/stage_render_release.py",
    "tools/tests/test_render_profile_promotion.py", "tools/tests/test_rgb_production_rendering.py",
    "tools/tests/test_p4_preparation_source.py", "docs/Display-Render-Profiles.md",
    "docs/Display-P4-Preparation.md", "tools/benchmarks/RgbTrialPageFlip.h",
    "tools/benchmarks/RgbTrialDirtyRows.h", "tools/benchmarks/RgbTrialDeferredRows.h",
    "tools/benchmarks/RgbTrialTileCopy.h",
)
MCU_PUBLIC_FILES = (
    "tools/boards/stage_render_release.py", "tools/boards/protect_p4_release_images.py",
    "tools/tests/test_p4_release_packaging.py", "tools/prepare_community_mcu.ps1",
    "tools/prepare_github_release.ps1", "docs/RELEASE-2.1.89RC.md",
)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def write_json(path, value):
    # Match the existing Windows PowerShell release catalog's whitespace.
    path.write_text(json.dumps(value, indent=4, separators=(",", ":  "), ensure_ascii=False) + "\n", encoding="utf-8")


def source_files(source):
    files = []
    for path in source.rglob("*"):
        relative = path.relative_to(source)
        if not path.is_file() or "build" in relative.parts or "__pycache__" in relative.parts:
            continue
        if (path.suffix.lower() in (".bin", ".elf", ".map", ".log", ".pem", ".key") or
                path.name in ("MasterPrivateConfig.h", "MasterBoardLocalConfig.h")):
            raise ValueError("Private configuration/artifact in source tree: " + str(relative))
        files.append((path, relative))
    return files


def prepare(mcu=False, p4_build=None, poe_build=None):
    release = ROOT / "GitHub-Release"
    catalog_path = release / "flasher/firmware-catalog.json"
    catalog = json.loads(catalog_path.read_text(encoding="utf-8-sig"))
    private = signing.load_private(ROOT / "Open Fume Extractor Signing Key/ofe_ed25519_private.pem")
    public = signing.load_public(ROOT / "Open Fume Extractor Signing Key/ofe_ed25519_public.pem")
    prepared = []
    # Preflight every selected export and source tree before changing the checkout.
    for ident, folder, board, target, version, chip in (MCU_TARGETS if mcu else TARGETS):
        source = (ROOT / "tools/tests/build-checks/community-mcu" if mcu else ROOT / "Module") / folder
        files = source_files(source)
        build = source / "build" / board
        if mcu and folder == "OpenFumeExtractorMCU_P4":
            build = p4_build
        elif mcu and folder == "OpenFumeExtractorMCU_P4_POE":
            build = poe_build
        app = (build / (folder + ".ino.bin")).read_bytes()
        merged = (build / (folder + ".ino.merged.bin")).read_bytes()
        info = signing.inspect_package(app)
        if (info.target, info.version) != (target, version):
            raise ValueError("Wrong/stale export for " + ident)
        if app[0] != 0xe9 or struct.unpack_from("<H", app, 12)[0] != chip:
            raise ValueError("Wrong ESP chip for " + ident)
        if merged[0x10000:0x10000 + len(app)] != app:
            raise ValueError("Merged image differs from application: " + ident)
        if mcu:
            if any(token in app for token in (b"Wrong developer password", b"Falsches Entwicklerpasswort", b"-Developer")):
                raise ValueError("Developer firmware must not be published: " + ident)
            if chip == 18:
                limits = (301, 399) if folder.endswith("_POE") else (1, 199)
                if struct.unpack_from("<HH", app, 15) != limits:
                    raise ValueError("Wrong application silicon limits: " + ident)
                if merged[0x2000] != 0xe9 or struct.unpack_from("<HH", merged, 0x2000 + 15) != limits:
                    raise ValueError("Wrong bootloader silicon limits: " + ident)
        elif b"render_profile\0" not in app or (chip == 9 and b"render_tile\0" not in app):
            raise ValueError("Export lacks the new production profile keys: " + ident)
        package, signed_info = signing.sign_package(private, app)
        signing.verify_package(package, public)
        row = next(item for item in catalog if item["id"] == ident)
        prepared.append((source, files, row, version, package, merged))
    for source, files, row, version, package, merged in prepared:
        ident = row["id"]
        destination = release / ("OpenFumeExtractorMaster" if mcu else "Module") / source.name
        for path, relative in files:
            output = destination / relative
            output.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(path, output)
        folder = release / "firmware" / ident
        folder.mkdir(parents=True, exist_ok=True)
        ota_name, merged_name = ident + "-" + version + ".bin", ident + "-" + version + "-merged.bin"
        (folder / ota_name).write_bytes(package)
        (folder / merged_name).write_bytes(merged)
        old_version = row["version"]
        row.update(version=version, ota="firmware/" + ident + "/" + ota_name,
                   merged="firmware/" + ident + "/" + merged_name, mergedSha256=sha(merged))
        manifest_path = release / row["manifest"]
        manifest = json.loads(manifest_path.read_text(encoding="utf-8-sig"))
        manifest["version"] = version
        manifest["builds"][0]["parts"][0]["path"] = "../../" + row["merged"]
        write_json(manifest_path, manifest)
        firmware_doc = release / "docs/FIRMWARE.md"
        lines = firmware_doc.read_text(encoding="utf-8-sig").splitlines()
        lines = [line.replace(old_version, version) if line.startswith("| " + ident + " |") else line
                 for line in lines]
        old_names = (ident + "-" + old_version + ".bin", ident + "-" + old_version + "-merged.bin")
        lines = [line for line in lines if not any(line.startswith("- `") and line.endswith("`" + name + "`")
                                                  for name in old_names)]
        index = lines.index("## SHA-256 checksums") + 1
        lines[index:index] = ["", f"- `{sha(package)}`  `{ota_name}`", f"- `{sha(merged)}`  `{merged_name}`"]
        firmware_doc.write_text("\n".join(lines) + "\n", encoding="utf-8")
        print("Validated, signed and staged:", ident, version)
    write_json(catalog_path, catalog)
    for relative in (MCU_PUBLIC_FILES if mcu else PUBLIC_FILES):
        destination = release / relative
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(ROOT / relative, destination)
    # Other target catalog entries, source trees, binaries and private diagnostics
    # are deliberately not imported by this partial publication.
    print("Other published firmware retained; no build, flash, commit or push performed.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stage", action="store_true", required=True)
    parser.add_argument("--mcu", action="store_true")
    parser.add_argument("--p4-build", type=Path)
    parser.add_argument("--poe-build", type=Path)
    arguments = parser.parse_args()
    if arguments.mcu and (not arguments.p4_build or not arguments.poe_build):
        parser.error("--mcu requires explicit --p4-build and --poe-build paths")
    prepare(arguments.mcu, arguments.p4_build, arguments.poe_build)
