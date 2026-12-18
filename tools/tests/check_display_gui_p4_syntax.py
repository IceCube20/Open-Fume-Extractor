"""Compile the current generated P4 UI with an existing P4 build's real flags.

Only compiler input in our test folder is written. The cached firmware and the
owner's Downloads sketch are never modified. This is not a full link or upload.
"""
import argparse
import json
import subprocess
from pathlib import Path

from check_display_board_syntax import ROOT, current_source, check


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cache", type=Path, required=True)
    parser.add_argument("--fqbn", help="Explicit installed board profile if Arduino removed its command cache")
    args = parser.parse_args()
    name = "DisplayModule_P4_800x480"
    folder = ROOT / "Module" / name
    command_cache = args.cache / "compile_commands.json"
    if not command_cache.is_file():
        if not args.fqbn:
            parser.error("Arduino command cache is missing; pass the verified --fqbn")
        previous = ROOT / "tools/tests/build-checks/display-gui-p4-syntax" / (name + ".cpp")
        check(name, args.cache.name, fqbn=args.fqbn, prototype_source=previous)
        return
    database = json.loads(command_cache.read_text())
    entry = next(item for item in database if Path(item["file"]).name == name + ".ino.cpp")
    build = ROOT / "tools/tests/build-checks/display-gui-p4-syntax"
    build.mkdir(parents=True, exist_ok=True)
    source = build / (name + ".cpp")
    current = current_source(folder, name, args.cache, prototype_source=source)
    # Older Arduino caches predate the fallible PSRAM-cache initializer.
    # Update only the generated test prototype, never the owner's cached build.
    current = current.replace('static void init_psram_caches();', 'static bool init_psram_caches();')
    source.write_text(current, encoding="utf-8")
    command = [entry["arguments"][0], "-fsyntax-only", "-I" + str(folder), "-I" + str(folder / "src")]
    skip = False
    for argument in entry["arguments"][1:]:
        if skip:
            skip = False
        elif argument == "-o":
            skip = True
        elif argument not in ("-c", "-MMD", entry["file"]):
            command.append(argument)
    command.append(str(source))
    subprocess.run(command, check=True, cwd=ROOT, timeout=180)
    print("PASS: generated P4 sketch, GUI task and project headers with installed P4 SDK/PPA compiler flags")


if __name__ == "__main__":
    main()
