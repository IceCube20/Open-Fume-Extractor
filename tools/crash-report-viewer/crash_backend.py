"""Offline ESP core-dump inspection. No serial ports or network requests."""

from __future__ import annotations

import argparse
import contextlib
import hashlib
import importlib.util
import io
import json
import os
from pathlib import Path
import re
import shutil
import signal
import struct
import subprocess
import sys
import tempfile
import time
from datetime import datetime

HERE = Path(__file__).resolve().parent
MAX_DUMP = 2 * 1024 * 1024
MAX_ELF = 512 * 1024 * 1024
NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)
ANSI = re.compile(r"\x1b\[[0-?]*[ -/]*[@-~]")


class InputError(ValueError):
    pass


class AnalysisWorkspace:
    """Only the parent process owns and removes this one marked directory."""

    def __init__(self, base: Path | None = None):
        self.base = (base or Path(tempfile.gettempdir())).resolve()
        self.root = Path(tempfile.mkdtemp(prefix="ofe-crash-work-", dir=self.base)).resolve()
        self.owner = os.urandom(16).hex()
        (self.root / ".ofe-owner").write_text(self.owner, encoding="ascii")

    def cleanup(self) -> str:
        if not self.root.exists():
            return ""
        self._check_path()
        if (self.root / ".ofe-owner").read_text(encoding="ascii") != self.owner:
            raise InputError("Temp-Ordner geh\u00f6rt nicht zu dieser Auswertung; nichts gel\u00f6scht.")
        for delay in (0, 0.05, 0.1, 0.2, 0.4, 0.8):
            if delay:
                time.sleep(delay)
            self._check_path()
            try:
                shutil.rmtree(self.root)
                return ""
            except FileNotFoundError:
                return ""
            except OSError:
                if not self.root.exists():
                    return ""
        return f"Windows blockiert weiterhin tempor\u00e4re Dateien unter {self.root}."

    def _check_path(self):
        if (self.root.parent != self.base or self.root.resolve() != self.root
                or not self.root.name.startswith("ofe-crash-work-") or self.root.is_symlink()):
            raise InputError("Unsicherer Temp-Pfad; nichts gel\u00f6scht.")


def decoder_path() -> Path | None:
    configured = os.environ.get("OFE_CRASH_DECODER_PATH")
    candidates = [Path(configured)] if configured else []
    candidates += [HERE / ".decoder", HERE.parent / "tests/build-checks/display-watchdog-python"]
    for candidate in candidates:
        if (candidate / "esp_coredump/__init__.py").is_file():
            return candidate
    return None


def activate_decoder() -> None:
    path = decoder_path()
    if path:
        sys.path.insert(0, str(path))
    if importlib.util.find_spec("esp_coredump") is None:
        raise InputError("Espressif-Decoder fehlt. Einmal 'Decoder installieren.cmd' starten.")


def validated_file(value: str, limit: int, label: str) -> Path:
    path = Path(value).expanduser().resolve()
    if not path.is_file():
        raise InputError(f"{label}: Datei nicht gefunden.")
    if not 0 < path.stat().st_size <= limit:
        raise InputError(f"{label}: Datei leer oder zu gro\u00df (max. {limit // 1024 // 1024} MiB).")
    return path


def digest(path: Path) -> str:
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def inspect_files(dump_name: str, elf_name: str = "") -> dict:
    dump = validated_file(dump_name, MAX_DUMP, "Crash-Dump")
    with dump.open("rb") as stream:
        header = stream.read(20)
    if len(header) < 20 or struct.unpack_from("<I", header)[0] != dump.stat().st_size:
        raise InputError("Kein vollst\u00e4ndiger roher ESP-Core-Dump. Bitte die Crash-.bin ausw\u00e4hlen, keine Firmware.")
    activate_decoder()
    from esp_coredump.corefile.loader import ESPCoreDumpFileLoader, parse_core_dump_info
    from esp_coredump.corefile.elf import ESPCoreDumpElfFile

    loader = ESPCoreDumpFileLoader(str(dump))
    try:
        chip = loader.target_methods.TARGET
        machine = 243 if chip in ("esp32p4", "esp32c2", "esp32c3", "esp32c5", "esp32c6", "esp32h2", "esp32c61") else 94
        loader.create_corefile(e_machine=machine)
        core = ESPCoreDumpElfFile(loader.core_elf_file, e_machine=machine)
        prefixes = [parse_core_dump_info(n.desc) for seg in core.note_segments for n in seg.note_secs
                    if n.name == b"ESP_CORE_DUMP_INFO"]
        prefix = next((p[1] for p in prefixes if p), "")
        if not re.fullmatch(r"[0-9a-f]{8,64}", prefix):
            raise InputError("Dump enth\u00e4lt keine verwendbare ELF-Build-Kennung; sichere Zuordnung nicht m\u00f6glich.")
        result = {"chip": chip, "chip_revision": loader.chip_rev, "dump": str(dump),
                  "dump_bytes": dump.stat().st_size, "dump_sha256": digest(dump),
                  "dump_elf_prefix": prefix, "elf": "", "elf_sha256": "", "match": None}
        if elf_name:
            elf = validated_file(elf_name, MAX_ELF, "Firmware-ELF")
            with elf.open("rb") as stream:
                ident = stream.read(20)
            if len(ident) < 20 or ident[:7] != b"\x7fELF\x01\x01\x01":
                raise InputError("Die Firmware muss eine 32-Bit Little-Endian ELF-Datei sein.")
            kind, arch = struct.unpack_from("<HH", ident, 16)
            if kind != 2 or arch != machine:
                raise InputError("ELF ist keine Firmware f\u00fcr die Architektur dieses Dumps.")
            result.update(elf=str(elf), elf_sha256=digest(elf))
            result["match"] = result["elf_sha256"].startswith(prefix)
        return result
    finally:
        for filename in loader.temp_files:
            Path(filename).unlink(missing_ok=True)


def version_key(path: Path) -> tuple:
    return tuple(int(part) for part in re.findall(r"\d+", str(path)))


def find_gdb(chip: str, explicit: str = "") -> Path | None:
    stem = "riscv32-esp-elf-gdb" if chip.startswith(("esp32p", "esp32c", "esp32h")) else f"xtensa-{chip}-elf-gdb"
    if explicit:
        candidate = Path(explicit).expanduser().resolve()
        if not candidate.is_file():
            raise InputError("Ausgew\u00e4hlter Debugger wurde nicht gefunden.")
        if candidate.stem.lower() != stem:
            raise InputError(f"Falscher Debugger: {stem} wird ben\u00f6tigt.")
        return candidate
    base = Path(os.environ.get("LOCALAPPDATA", str(Path.home() / ".local"))) / "Arduino15/packages/esp32/tools"
    families = ["riscv32-esp-elf-gdb"] if stem.startswith("riscv") else ["xtensa-esp-elf-gdb", "s3-gcc"]
    candidates = []
    for family in families:
        directory = base / family
        if directory.is_dir():
            candidates.extend(directory.glob(f"*/bin/{stem}.exe"))
    if candidates:
        return max(candidates, key=version_key)
    found = shutil.which(stem)
    return Path(found) if found else None


def render_report(result: dict) -> str:
    titles = {"ready": "Absturzbericht erstellt", "partial": "Teilbericht: Debugger-Auswertung fehlgeschlagen", "mismatch": "ELF passt nicht zum Absturz",
              "metadata": "Dump gepr\u00fcft \u00b7 ELF fehlt", "missing_debugger": "Passender Debugger fehlt",
              "error": "Auswertung nicht abgeschlossen", "cancelled": "Auswertung abgebrochen"}
    lines = ["OPEN FUME EXTRACTOR | CRASH REPORT", "=" * 56,
             titles.get(result["status"], result["status"]), "",
             "Auswertung: " + result.get("created", ""),
             "Dies ist kein Zeitstempel des Absturzes.", ""]
    if result.get("message"):
        lines += [result["message"], ""]
    if result.get("analysis_text"):
        lines += ["ESPRESSIF-AUSWERTUNG", "-" * 56, result["analysis_text"], ""]
    meta = result.get("metadata", {})
    if meta:
        match = {True: "PASSEND (gespeicherte Kennung)", False: "NICHT PASSEND", None: "Nicht gepr\u00fcft"}[meta["match"]]
        lines += [f"Chip:                 {meta['chip'].upper()}",
                  f"Siliziumrevision:     {meta['chip_revision']}",
                  f"Dump:                 {meta['dump']}",
                  f"Dump-Gr\u00f6\u00dfe:           {meta['dump_bytes']:,} Bytes",
                  f"Build-Kennung im Dump: {meta['dump_elf_prefix']}",
                  f"Firmware-ELF:         {meta['elf'] or '-'}",
                  f"ELF SHA-256:          {meta['elf_sha256'] or '-'}",
                  f"Zuordnung:            {match}",
                  "Die Dump-Kennung kann nur ein Pr\u00e4fix des ELF-Hashes sein.", ""]
    lines += ["HINWEISE", "-" * 56,
              "Ein gespeicherter Dump kann aus einer \u00e4lteren Firmware stammen.",
              "Ein Backtrace zeigt den Absturzort, nicht zwingend die urspr\u00fcngliche Ursache.",
              "ROM-Symbole sind ohne passende lokale ROM-ELF eventuell unvollst\u00e4ndig.",
              "Berichte und Dumps k\u00f6nnen vertrauliche Speicherinhalte enthalten."]
    return "\n".join(lines) + "\n"


def analyze(dump_name: str, elf_name: str = "", gdb_name: str = "", managed_cleanup: bool = False) -> dict:
    result = {"schema": 1, "created": datetime.now().astimezone().isoformat(timespec="seconds"),
              "status": "error", "metadata": {}, "message": "", "analysis_text": "", "analysis": None,
              "decoder_output": ""}
    output = io.StringIO()
    os.environ.update(NO_COLOR="1", TERM="dumb", COLUMNS="110", DEBUGINFOD_URLS="")
    with contextlib.redirect_stdout(output), contextlib.redirect_stderr(output):
        try:
            meta = inspect_files(dump_name, elf_name)
            result["metadata"] = meta
            if not meta["elf"]:
                result.update(status="metadata", message="Zum Dekodieren bitte die ELF genau des abgest\u00fcrzten Builds ausw\u00e4hlen.")
            elif not meta["match"]:
                result.update(status="mismatch", message="Keine Quellcodezuordnung ausgef\u00fchrt. Bitte die damalige ELF ausw\u00e4hlen; ein neuer Build ist kein Ersatz.")
            else:
                gdb = find_gdb(meta["chip"], gdb_name)
                if not gdb:
                    result.update(status="missing_debugger", message="Espressif-GDB fehlt. Unter 'Debugger' die passende Arduino-GDB-Datei ausw\u00e4hlen oder das ESP32-Boardpaket installieren.")
                else:
                    from esp_coredump import CoreDump

                    class OfflineCoreDump(CoreDump):
                        def get_gdb_args(self, *args, **kwargs):
                            args = super().get_gdb_args(*args, **kwargs)
                            return [args[0], "--nx", "-iex", "set auto-load off", "-iex",
                                    "set debuginfod enabled off", *args[1:]]

                        def get_rom_elf_path(self, chip_rev, target):
                            return ""

                    # The GUI worker and all of its GDB subprocesses stay hidden on Windows.
                    original_popen = subprocess.Popen
                    children = []

                    def hidden_popen(*args, **kwargs):
                        kwargs["creationflags"] = kwargs.get("creationflags", 0) | NO_WINDOW
                        child = original_popen(*args, **kwargs)
                        children.append(child)
                        return child

                    core = OfflineCoreDump(chip=meta["chip"], core=meta["dump"], core_format="raw",
                                           prog=meta["elf"], gdb=str(gdb), gdb_timeout_sec=5)
                    start = output.tell()
                    try:
                        subprocess.Popen = hidden_popen
                        with tempfile.TemporaryDirectory(prefix="ofe-crash-report-", ignore_cleanup_errors=True) as temp:
                            previous_temp = tempfile.tempdir
                            try:
                                tempfile.tempdir = temp
                                if meta["chip"].startswith(("esp32p", "esp32c", "esp32h")):
                                    report = Path(temp) / "analysis.json"
                                    core.analyze(json_path=str(report))
                                    result["analysis"] = json.loads(report.read_text(encoding="utf-8"))
                                else:
                                    core.info_corefile()
                            finally:
                                gdb_session = getattr(core, "gdb_esp", None)
                                if gdb_session:
                                    gdb_session.close()
                                tempfile.tempdir = previous_temp
                        if Path(temp).exists() and not managed_cleanup:
                            result["message"] = f"Auswertung abgeschlossen. Windows blockiert noch tempor\u00e4re Dateien unter {temp}."
                        analysis_text = ANSI.sub("", output.getvalue()[start:]).strip()
                        analysis_text = re.sub(r"^Report written to [^\n]*\n?", "", analysis_text).strip()
                        result.update(status="ready", analysis_text=analysis_text)
                        if result["analysis"] and any(w.get("code") == "gdb_failed" for w in result["analysis"].get("warnings", [])):
                            result.update(status="partial", message="Nur Teilbericht: GDB konnte nicht vollst\u00e4ndig auswerten. Details unter Decoder-Ausgabe.")
                    finally:
                        subprocess.Popen = original_popen
                        for child in children:
                            finish_process(child)
        except (Exception, SystemExit) as error:
            result.update(status="error", message=f"{type(error).__name__}: {error}")
    result["decoder_output"] = ANSI.sub("", output.getvalue()).strip()
    result["report"] = render_report(result)
    return result


def stop_process_tree(process: subprocess.Popen) -> None:
    if process.poll() is not None:
        return
    if os.name == "nt":
        subprocess.run(["taskkill", "/PID", str(process.pid), "/T", "/F"],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                       creationflags=NO_WINDOW, timeout=10, check=False)
    else:
        try:
            os.killpg(process.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass


def worker_command(dump: str, elf: str, gdb: str) -> list[str]:
    python = Path(sys.executable)
    if python.name.lower() == "pythonw.exe":
        python = python.with_name("python.exe")
    return [str(python), str(Path(__file__).resolve()), "--worker", "--dump", dump, "--elf", elf, "--gdb", gdb]


def finish_process(process: subprocess.Popen) -> None:
    """Wait for our own process, then close its pipes before removing its files."""
    try:
        if process.poll() is None:
            process.terminate()
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait(timeout=5)
    finally:
        for stream in (process.stdin, process.stdout, process.stderr):
            if stream and not stream.closed:
                stream.close()


def run_worker(dump: str, elf: str = "", gdb: str = "", cancel=None, timeout: float = 180) -> dict:
    workspace = AnalysisWorkspace()
    process = None
    result = None
    error = None
    cleanup_note = ""
    try:
        env = os.environ.copy()
        env.update(PYTHONIOENCODING="utf-8", TEMP=str(workspace.root), TMP=str(workspace.root), TMPDIR=str(workspace.root))
        process = subprocess.Popen(worker_command(dump, elf, gdb), stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                   encoding="utf-8", errors="replace", env=env,
                                   creationflags=NO_WINDOW, start_new_session=os.name != "nt")
        started = time.monotonic()
        while True:
            if cancel is not None and cancel.is_set():
                raise InputError("Auswertung abgebrochen.")
            if time.monotonic() - started > timeout:
                raise InputError(f"Zeitlimit erreicht ({timeout:g} Sekunden).")
            try:
                stdout, stderr = process.communicate(timeout=0.2)
                break
            except subprocess.TimeoutExpired:
                continue
        if cancel is not None and cancel.is_set():
            raise InputError("Auswertung abgebrochen.")
        if process.returncode:
            raise InputError((stderr or stdout or "Decoder konnte nicht gestartet werden.")[-5000:])
        result = json.loads(stdout)
    except Exception as exc:
        error = exc
    finally:
        try:
            if process:
                try:
                    if process.poll() is None:
                        stop_process_tree(process)
                finally:
                    finish_process(process)
        finally:
            cleanup_note = workspace.cleanup()
    if error:
        raise InputError(str(error) + ("\n" + cleanup_note if cleanup_note else "")) from error
    if cleanup_note:
        result["message"] = "\n".join(filter(None, (result.get("message", ""), cleanup_note)))
    result["report"] = render_report(result)
    return result


def export_report(result: dict, destination: str, kind: str) -> None:
    target = Path(destination).expanduser().resolve()
    inputs = [Path(result.get("metadata", {}).get(key, "")).resolve()
              for key in ("dump", "elf") if result.get("metadata", {}).get(key)]
    if target in inputs:
        raise InputError("Eingabedateien d\u00fcrfen nicht \u00fcberschrieben werden.")
    if kind not in ("txt", "json"):
        raise InputError("Unbekanntes Exportformat.")
    content = result["report"] if kind == "txt" else json.dumps(result, ensure_ascii=False, indent=2)
    target.write_text(content, encoding="utf-8")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dump", required=True)
    parser.add_argument("--elf", default="")
    parser.add_argument("--gdb", default="")
    parser.add_argument("--worker", action="store_true", help=argparse.SUPPRESS)
    args = parser.parse_args()
    result = analyze(args.dump, args.elf, args.gdb, managed_cleanup=True) if args.worker else run_worker(args.dump, args.elf, args.gdb)
    print(json.dumps(result, ensure_ascii=True))


if __name__ == "__main__":
    main()
