"""Offline viewer regression tests; never connects to a device."""

import importlib.util
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import threading
import time
import unittest
import zipfile
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
VIEWER = ROOT / "tools/crash-report-viewer"
sys.path.insert(0, str(VIEWER))
import crash_backend as backend


class DistributionTests(unittest.TestCase):
    def test_portable_zip_contains_only_selected_sources(self):
        spec = importlib.util.spec_from_file_location("viewer_package", VIEWER / "build_package.py")
        package = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(package)
        with tempfile.TemporaryDirectory() as temp:
            target = Path(temp) / "viewer.zip"
            package.build_archive(target)
            with zipfile.ZipFile(target) as archive:
                self.assertIsNone(archive.testzip())
                self.assertEqual(set(archive.namelist()), {"OFE-Crash-Viewer/" + name for name in (*package.FILES, "LICENSE")})
                self.assertNotIn(b"--worker", archive.read("OFE-Crash-Viewer/Start-OFE-Crash-Viewer.cmd"))

    def test_source_sync_includes_starters_but_not_dependencies(self):
        spec = importlib.util.spec_from_file_location("viewer_sync", ROOT / "tools/sync_public_sources.py")
        sync = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(sync)
        with tempfile.TemporaryDirectory() as temp:
            folder = Path(temp)
            (folder / "start.cmd").write_text("@echo off")
            (folder / ".gitignore").write_text(".decoder/")
            (folder / ".decoder").mkdir()
            (folder / ".decoder/private.py").write_text("not for publication")
            (folder / "MasterPrivateConfig.h").write_text("not for publication")
            names = {path.name for path in sync.files(folder)}
            self.assertEqual(names, {"start.cmd", ".gitignore"})


class BackendTests(unittest.TestCase):
    def test_bad_inputs(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "not a dump.bin"
            path.write_bytes(b"not a core dump")
            with self.assertRaises(backend.InputError):
                backend.inspect_files(str(path))
            result = backend.analyze(str(path))
            self.assertEqual(result["status"], "error")
            self.assertIn("Keine Firmware", result["message"].replace("keine Firmware", "Keine Firmware"))

    def test_empty_and_missing(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "empty.bin"
            path.touch()
            for name in (str(path), str(path.with_name("missing.bin"))):
                self.assertEqual(backend.analyze(name)["status"], "error")

    def test_size_limits(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "big.bin"
            with path.open("wb") as stream:
                stream.truncate(backend.MAX_DUMP + 1)
            self.assertEqual(backend.analyze(str(path))["status"], "error")

    def test_mismatch_never_launches_gdb(self):
        meta = {"chip": "esp32p4", "chip_revision": 302, "dump": "crash.bin", "dump_bytes": 100,
                "dump_elf_prefix": "abcdef123", "elf": "wrong.elf", "elf_sha256": "0" * 64, "match": False}
        with patch.object(backend, "inspect_files", return_value=meta), patch.object(backend, "find_gdb") as find:
            result = backend.analyze("crash.bin", "wrong.elf")
            find.assert_not_called()
        self.assertEqual(result["status"], "mismatch")
        self.assertIsNone(result["analysis"])
        self.assertIn("NICHT PASSEND", result["report"])

    def test_wrong_gdb_architecture(self):
        with tempfile.TemporaryDirectory() as temp:
            wrong = Path(temp) / "xtensa-esp32-elf-gdb.exe"
            wrong.touch()
            with self.assertRaises(backend.InputError):
                backend.find_gdb("esp32p4", str(wrong))

    def test_xtensa_uses_info_corefile(self):
        import types
        calls = []

        class FakeCoreDump:
            def __init__(self, **kwargs):
                calls.append(kwargs)

            def info_corefile(self):
                calls.append("info_corefile")
                print("CURRENT THREAD STACK: loopTask")

        meta = {"chip": "esp32s3", "chip_revision": 0, "dump": "crash.bin", "dump_bytes": 100,
                "dump_elf_prefix": "abcdef123", "elf": "firmware.elf", "elf_sha256": "abcdef123" + "0" * 55, "match": True}
        with patch.object(backend, "inspect_files", return_value=meta), \
             patch.object(backend, "find_gdb", return_value=Path("xtensa-esp32s3-elf-gdb.exe")), \
             patch.dict(sys.modules, {"esp_coredump": types.SimpleNamespace(CoreDump=FakeCoreDump)}):
            result = backend.analyze("crash.bin", "firmware.elf")
        self.assertEqual(result["status"], "ready")
        self.assertIn("info_corefile", calls)
        self.assertIn("loopTask", result["analysis_text"])

    def test_gdb_failure_is_partial_not_success(self):
        import types

        class FakeCoreDump:
            def __init__(self, **kwargs):
                pass

            def analyze(self, json_path):
                Path(json_path).write_text(json.dumps({"warnings": [{"code": "gdb_failed"}]}), encoding="utf-8")
                print("GDB could not start")

        meta = {"chip": "esp32p4", "chip_revision": 302, "dump": "crash.bin", "dump_bytes": 100,
                "dump_elf_prefix": "abcdef123", "elf": "firmware.elf", "elf_sha256": "abcdef123" + "0" * 55, "match": True}
        with patch.object(backend, "inspect_files", return_value=meta), \
             patch.object(backend, "find_gdb", return_value=Path("riscv32-esp-elf-gdb.exe")), \
             patch.dict(sys.modules, {"esp_coredump": types.SimpleNamespace(CoreDump=FakeCoreDump)}):
            result = backend.analyze("crash.bin", "firmware.elf")
        self.assertEqual(result["status"], "partial")
        self.assertIn("Teilbericht", result["report"])

    def test_export_and_input_protection(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "input.bin"
            source.write_bytes(b"original")
            result = {"metadata": {"dump": str(source)}, "report": "Lesbarer Bericht: \u00e4\u00f6\u00fc\n", "status": "metadata"}
            for kind in ("txt", "json"):
                target = root / ("report." + kind)
                backend.export_report(result, str(target), kind)
                if kind == "json":
                    self.assertEqual(json.loads(target.read_text(encoding="utf-8")), result)
                else:
                    self.assertEqual(target.read_text(encoding="utf-8"), result["report"])
            with self.assertRaises(backend.InputError):
                backend.export_report(result, str(source), "txt")
            self.assertEqual(source.read_bytes(), b"original")

    def test_worker_command_keeps_paths_as_arguments(self):
        args = backend.worker_command('C:/some folder/a & b.bin', 'C:/some folder/a.elf', '')
        self.assertEqual(args[args.index("--dump") + 1], 'C:/some folder/a & b.bin')
        self.assertNotIn("shell", args)

    def test_stopped_process_is_not_killed_again(self):
        process = unittest.mock.Mock()
        process.poll.return_value = 0
        with patch.object(backend.subprocess, "run") as run:
            backend.stop_process_tree(process)
            run.assert_not_called()


class WorkspaceTests(unittest.TestCase):
    def test_only_owned_directory_is_removed(self):
        with tempfile.TemporaryDirectory() as temp:
            base = Path(temp)
            other = base / "other"
            other.mkdir()
            keep = other / "input.bin"
            keep.write_bytes(b"keep")
            workspace = backend.AnalysisWorkspace(base)
            (workspace.root / "nested").mkdir()
            (workspace.root / "nested/report.json").write_text("{}")
            self.assertEqual(workspace.cleanup(), "")
            self.assertFalse(workspace.root.exists())
            self.assertEqual(keep.read_bytes(), b"keep")

    def test_wrong_owner_and_outside_path_are_rejected(self):
        with tempfile.TemporaryDirectory() as temp:
            workspace = backend.AnalysisWorkspace(Path(temp))
            marker = workspace.root / ".ofe-owner"
            marker.write_text("someone else", encoding="ascii")
            with self.assertRaises(backend.InputError):
                workspace.cleanup()
            self.assertTrue(workspace.root.exists())
            marker.write_text(workspace.owner, encoding="ascii")
            original = workspace.root
            workspace.root = Path(temp)
            with self.assertRaises(backend.InputError):
                workspace.cleanup()
            workspace.root = original
            self.assertEqual(workspace.cleanup(), "")

    def test_transient_windows_lock_is_retried(self):
        with tempfile.TemporaryDirectory() as temp:
            workspace = backend.AnalysisWorkspace(Path(temp))
            real_remove = backend.shutil.rmtree
            calls = []

            def remove(path):
                calls.append(path)
                if len(calls) == 1:
                    # A partial rmtree can already have removed the marker.
                    (path / ".ofe-owner").unlink()
                    raise PermissionError("sharing violation")
                real_remove(path)

            with patch.object(backend.shutil, "rmtree", side_effect=remove), patch.object(backend.time, "sleep"):
                self.assertEqual(workspace.cleanup(), "")
            self.assertEqual(len(calls), 2)
            self.assertFalse(workspace.root.exists())

    def test_persistent_lock_is_reported_not_hidden(self):
        with tempfile.TemporaryDirectory() as temp:
            workspace = backend.AnalysisWorkspace(Path(temp))
            with patch.object(backend.shutil, "rmtree", side_effect=PermissionError("locked")) as remove, \
                 patch.object(backend.time, "sleep"):
                note = workspace.cleanup()
            self.assertIn(str(workspace.root), note)
            self.assertEqual(remove.call_count, 6)
            self.assertTrue(workspace.root.exists())
            self.assertEqual(workspace.cleanup(), "")

    def run_child(self, script, **kwargs):
        made = []
        real_workspace = backend.AnalysisWorkspace

        def create():
            workspace = real_workspace()
            made.append(workspace.root)
            return workspace

        try:
            with patch.object(backend, "AnalysisWorkspace", side_effect=create), \
                 patch.object(backend, "worker_command", return_value=[sys.executable, "-c", script]):
                return backend.run_worker("unused.bin", **kwargs)
        finally:
            self.assertEqual(len(made), 1)
            self.assertFalse(made[0].exists(), "Worker workspace was left behind")

    def test_waits_until_worker_releases_open_file(self):
        result = self.run_child("import os,json,time; from pathlib import Path; "
                                "f=open(Path(os.environ['TEMP'])/'held.bin','wb'); f.write(b'private'); f.flush(); "
                                "print(json.dumps({'status':'ready','metadata':{},'created':'test','message':'','analysis_text':'ok'}),flush=True); "
                                "time.sleep(0.2)")
        self.assertEqual(result["status"], "ready")
        self.assertEqual(result["message"], "")

    def test_failed_worker_and_timeout_are_cleaned(self):
        prefix = ("import os,time; from pathlib import Path; "
                  "f=open(Path(os.environ['TEMP'])/'held.bin','wb'); ")
        with self.assertRaises(backend.InputError):
            self.run_child(prefix + "raise SystemExit(3)")
        with self.assertRaisesRegex(backend.InputError, "Zeitlimit"):
            self.run_child(prefix + "time.sleep(30)", timeout=0.2)

    def test_cancel_terminates_own_child_before_cleanup(self):
        cancel = threading.Event()
        child = "import os,time; from pathlib import Path; f=open(Path(os.environ['TEMP'])/'child-held.bin','wb'); time.sleep(30)"
        parent = ("import subprocess,sys,time; "
                  f"p=subprocess.Popen([sys.executable,'-c',{child!r}],creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0)); time.sleep(30)")
        timer = threading.Timer(0.8, cancel.set)
        timer.start()
        try:
            with self.assertRaisesRegex(backend.InputError, "abgebrochen"):
                self.run_child(parent, cancel=cancel)
        finally:
            timer.cancel()
            timer.join()


class DecoderIntegrationTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.fixture = ROOT / "tools/tests/build-checks/p4-display-iwdt-7f7965c34"
        cls.dump = cls.fixture / "readout-20261222-101148/coredump.bin"
        cls.elf = cls.fixture / "DisplayModule_P4_800x480-7f7965c34.elf"
        if not cls.dump.is_file() or not cls.elf.is_file() or not backend.decoder_path():
            raise unittest.SkipTest("Local archived dump/ELF/decoder not present")
        cls.temp = tempfile.TemporaryDirectory(prefix="ofe-viewer-test-")
        data = cls.dump.read_bytes()
        cls.raw = Path(cls.temp.name) / "crash test & spaces.bin"
        cls.raw.write_bytes(data[:struct.unpack_from("<I", data)[0]])

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def test_real_dump_and_matching_elf(self):
        meta = backend.inspect_files(str(self.raw), str(self.elf))
        self.assertTrue(meta["match"])
        self.assertEqual(meta["chip"], "esp32p4")
        self.assertTrue(meta["elf_sha256"].startswith("7f7965c34"))

    def test_corrupt_real_dump_rejected(self):
        data = bytearray(self.raw.read_bytes())
        data[-1] ^= 0x80
        bad = Path(self.temp.name) / "corrupt.bin"
        bad.write_bytes(data)
        self.assertEqual(backend.analyze(str(bad), str(self.elf))["status"], "error")

    def test_metadata_only(self):
        result = backend.analyze(str(self.raw))
        self.assertEqual(result["status"], "metadata")
        self.assertIsNone(result["metadata"]["match"])

    def test_worker_success_with_real_gdb(self):
        if not backend.find_gdb("esp32p4"):
            self.skipTest("No local RISC-V GDB")
        result = backend.run_worker(str(self.raw), str(self.elf), timeout=170)
        self.assertEqual(result["status"], "ready", result.get("message"))
        self.assertTrue(result["metadata"]["match"])
        self.assertIn("wdt", result["analysis_text"].lower())
        self.assertIn("IDLE0", result["analysis_text"])
        self.assertIn("esp_cpu_wait_for_intr", result["analysis_text"])
        self.assertIsInstance(result["analysis"], dict)
        self.assertNotIn("gdb_failed", [w["code"] for w in result["analysis"]["warnings"]])
        self.assertNotIn("Windows blockiert", result["message"])


@unittest.skipUnless(os.environ.get("OFE_CRASH_VIEWER_UI_TEST") == "1", "Native UI tests are opt-in")
class ViewerUITests(unittest.TestCase):
    def test_native_window_analysis_export_cancel_and_layout(self):
        import tkinter as tk
        import crash_viewer
        crash_viewer.enable_dpi_awareness()
        root = tk.Tk()
        app = crash_viewer.CrashViewer(root)
        screenshots = ROOT / "tools/tests/build-checks/crash-viewer"
        screenshots.mkdir(parents=True, exist_ok=True)
        fixture = ROOT / "tools/tests/build-checks/p4-display-iwdt-7f7965c34"
        try:
            with tempfile.TemporaryDirectory() as temp:
                original = (fixture / "readout-20261222-101148/coredump.bin").read_bytes()
                dump = Path(temp) / "crash test.bin"
                dump.write_bytes(original[:struct.unpack_from("<I", original)[0]])
                elf = fixture / "DisplayModule_P4_800x480-7f7965c34.elf"
                app.dump.set(str(dump))
                app.elf.set(str(elf))
                app.start()
                deadline = time.monotonic() + 160
                while app.busy and time.monotonic() < deadline:
                    root.update()
                    time.sleep(0.03)
                self.assertFalse(app.busy)
                self.assertEqual(app.result["status"], "ready", app.result.get("message"))
                self.assertEqual(str(app.text_button.cget("state")), "normal")
                for kind in ("txt", "json"):
                    target = Path(temp) / ("ui-report." + kind)
                    with patch.object(crash_viewer.filedialog, "asksaveasfilename", return_value=str(target)):
                        app.export(kind)
                    self.assertTrue(target.is_file())
                    if kind == "json":
                        self.assertEqual(json.loads(target.read_text(encoding="utf-8"))["status"], "ready")
                for width, height in ((1080, 800), (760, 630)):
                    root.geometry(f"{width}x{height}+12+12")
                    root.attributes("-topmost", True)
                    root.update()
                    for control in app.file_controls + [app.run_button, app.stop_button, app.text_button, app.json_button]:
                        self.assertLessEqual(control.winfo_rootx() + control.winfo_width(), root.winfo_rootx() + root.winfo_width())
                        self.assertLessEqual(control.winfo_rooty() + control.winfo_height(), root.winfo_rooty() + root.winfo_height())
                    time.sleep(0.3)
                    image = str(screenshots / f"viewer-{width}.png").replace("'", "''")
                    x, y = root.winfo_rootx(), root.winfo_rooty()
                    w, h = root.winfo_width(), root.winfo_height()
                    command = ("Add-Type -AssemblyName System.Drawing; "
                               f"$b=New-Object System.Drawing.Bitmap({w},{h}); "
                               "$g=[System.Drawing.Graphics]::FromImage($b); "
                               f"$g.CopyFromScreen({x},{y},0,0,$b.Size); "
                               f"$b.Save('{image}'); $g.Dispose(); $b.Dispose()")
                    subprocess.run(["powershell", "-NoProfile", "-Command", command], check=True,
                                   creationflags=backend.NO_WINDOW, capture_output=True)
                root.attributes("-topmost", False)
                sleeper = [sys.executable, "-c", "import time; time.sleep(30)"]
                with patch.object(backend, "worker_command", return_value=sleeper):
                    app.start()
                    time.sleep(0.1)
                time.sleep(0.2)
                app.cancel.set()
                deadline = time.monotonic() + 15
                while app.busy and time.monotonic() < deadline:
                    root.update()
                    time.sleep(0.03)
                self.assertFalse(app.busy)
                self.assertIsNone(app.result)
                self.assertIn("abgebrochen", app.report_text.get("1.0", "end"))
        finally:
            root.destroy()


if __name__ == "__main__":
    unittest.main(verbosity=2)
