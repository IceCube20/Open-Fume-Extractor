"""Package only the public viewer sources, never dumps, tools or dependencies."""

import argparse
from pathlib import Path
import zipfile

HERE = Path(__file__).resolve().parent
FILES = ("crash_backend.py", "crash_viewer.py", "Start-OFE-Crash-Viewer.cmd",
         "Decoder installieren.cmd", "requirements.txt", "README.md", "README.en.md", ".gitignore")


def build_archive(destination: Path) -> None:
    root = HERE.parents[1]
    license_path = root / "LICENSE"
    if not license_path.is_file():
        license_path = root / "GitHub-Release/LICENSE"
    sources = [(name, HERE / name) for name in FILES] + [("LICENSE", license_path)]
    payloads = []
    for name, path in sources:
        if not path.is_file() or path.is_symlink():
            raise ValueError("Missing or unsafe package input: " + str(path))
        payloads.append(("OFE-Crash-Viewer/" + name, path.read_bytes()))
    destination.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(destination, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for name, data in payloads:
            info = zipfile.ZipInfo(name, date_time=(2026, 12, 29, 0, 0, 0))
            archive.writestr(info, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=HERE.parent / "OFE-Crash-Viewer.zip")
    args = parser.parse_args()
    build_archive(args.output)
    print("Packaged: " + str(args.output.resolve()))
