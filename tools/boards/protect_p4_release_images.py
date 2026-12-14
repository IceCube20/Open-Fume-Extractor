"""Constrain existing P4 release images without compiling or changing their payload."""
import argparse
import hashlib
import io
import json
from pathlib import Path
import shutil
import struct

from esptool.bin_image import LoadFirmwareImage

ROOT = Path(__file__).resolve().parents[2]
SKETCH = "OpenFumeExtractorMCU_P4.ino"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def protect_image(data, minimum=1, maximum=199):
    if not 0 <= minimum <= maximum <= 65535:
        raise ValueError("Invalid revision range")
    if len(data) < 56 or data[0] != 0xe9 or struct.unpack_from("<H", data, 12)[0] != 18:
        raise ValueError("An ESP32-P4 image is required")
    image = LoadFirmwareImage("esp32p4", data)
    image.verify()
    if not image.append_digest:
        raise ValueError("A digest-protected, unpadded image is required")
    if data[-32:] != hashlib.sha256(data[:-32]).digest():
        raise ValueError("Invalid digest, signed package or trailing padding")
    if image.checksum != image.calculate_checksum():
        raise ValueError("Invalid segment checksum")
    image.min_rev_full = minimum
    image.max_rev_full = maximum
    # Use esptool's structured header writer. Reserializing whole segments would
    # reorder flash mappings when starting from BIN rather than ELF sections.
    buffer = io.BytesIO(data[:-32])
    buffer.seek(8)
    image.save_extended_header(buffer)
    body = buffer.getvalue()
    protected = body + hashlib.sha256(body).digest()
    allowed = set(range(15, 19)) | set(range(len(data) - 32, len(data)))
    if len(protected) != len(data) or any(a != b and index not in allowed
                                        for index, (a, b) in enumerate(zip(data, protected))):
        raise ValueError("Refusing a change outside revision fields/digest")
    check = LoadFirmwareImage("esp32p4", protected)
    check.verify()
    if (check.min_rev_full, check.max_rev_full) != (minimum, maximum):
        raise ValueError("Revisions did not round-trip")
    if check.checksum != check.calculate_checksum():
        raise ValueError("Changed segment checksum")
    if [(s.addr, s.data) for s in check.segments] != [(s.addr, s.data) for s in image.segments]:
        raise ValueError("Compiled segments changed")
    return protected


def protect_merged(merged, old_boot, new_boot, old_app, new_app, boot_offset=0x2000):
    if len(old_boot) != len(new_boot) or len(old_app) != len(new_app):
        raise ValueError("Image lengths changed")
    boot_end = boot_offset + len(old_boot)
    if boot_offset < 0 or boot_end > 0x8000 or merged[boot_offset:boot_end] != old_boot:
        raise ValueError("Merged bootloader does not match export")
    if merged[0x10000:0x10000 + len(old_app)] != old_app:
        raise ValueError("Merged application does not match export")
    result = bytearray(merged)
    result[boot_offset:boot_end] = new_boot
    result[0x10000:0x10000 + len(new_app)] = new_app
    if (result[:boot_offset] != merged[:boot_offset] or
            result[boot_end:0x10000] != merged[boot_end:0x10000] or
            result[0x10000 + len(old_app):] != merged[0x10000 + len(old_app):]):
        raise ValueError("Unrelated merged data changed")
    return bytes(result)


def prepare(build, destination):
    build, destination = build.resolve(), destination.resolve()
    allowed = (ROOT / "tools/tests/build-checks").resolve()
    if destination == build or not destination.is_relative_to(allowed):
        raise ValueError("Use a separate output directory inside build-checks")
    app_name, boot_name, merged_name = (SKETCH + suffix for suffix in
                                       (".bin", ".bootloader.bin", ".merged.bin"))
    original = {name: (build / name).read_bytes() for name in (app_name, boot_name, merged_name)}
    outputs = {app_name: protect_image(original[app_name]),
               boot_name: protect_image(original[boot_name])}
    boot_offset = LoadFirmwareImage("esp32p4", original[boot_name]).ROM_LOADER.BOOTLOADER_FLASH_OFFSET
    outputs[merged_name] = protect_merged(original[merged_name], original[boot_name], outputs[boot_name],
                                          original[app_name], outputs[app_name], boot_offset)
    # Never overwrite an earlier, different protected artifact.
    for name, data in outputs.items():
        if (destination / name).exists() and (destination / name).read_bytes() != data:
            raise ValueError("Existing protected artifact differs: " + name)
    destination.mkdir(parents=True, exist_ok=True)
    for name, data in outputs.items():
        (destination / name).write_bytes(data)
    partition = build / (SKETCH + ".partitions.bin")
    if partition.exists():
        shutil.copyfile(partition, destination / partition.name)
    report = {"operation": "revision header/digest packaging only; NOT compiled or flashed",
              "min_rev_full": 1, "max_rev_full": 199, "bootloader_offset": boot_offset,
              "compiled_segments_unchanged": True,
              "files": {name: {"input_sha256": sha(original[name]), "output_sha256": sha(data),
                                "bytes": len(data)} for name, data in outputs.items()}}
    (destination / "revision-packaging.json").write_text(json.dumps(report, indent=2) + "\n")
    print("PASS: application and bootloader restricted to PRE-V3; all compiled segments unchanged")
    print("Protected release inputs:", destination)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    arguments = parser.parse_args()
    prepare(arguments.build, arguments.output)
