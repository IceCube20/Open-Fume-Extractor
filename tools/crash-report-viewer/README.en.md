# OFE Crash Viewer

[Deutsch](README.md)

Local Windows desktop viewer for ESP32, ESP32-S3 and ESP32-P4 crash dumps. It does not connect to, flash or modify a device.

1. Double-click **Start-OFE-Crash-Viewer.cmd**.
2. Select the downloaded crash `.bin` under **Crash-Dump**.
3. Select the `.elf` from the exact crashed firmware build under **Firmware-ELF**.
4. Click **Bericht erstellen**. Export using **Text exportieren** or **JSON exportieren**.

The interface is German; Espressif's original diagnostic output is retained. Without an ELF, the viewer validates the dump and shows its saved build ID. Mismatched ELFs are rejected before symbolization. Some SDKs store only a hash prefix; this comparison is not an authenticity check. The report creation time is not the time of the crash.

## Requirements

- Python 3.11+ with Tkinter.
- `esp-coredump==1.19.0`: automatically uses `OFE_CRASH_DECODER_PATH`, the local `.decoder` folder, the project's existing `tools/tests/build-checks/display-watchdog-python` directory, or the active Python environment, in that order.
- Espressif GDB from Arduino's ESP32 board package. Standard Arduino15 installations are detected automatically. Select a custom executable under **Debugger** if necessary. ESP32/S3 require their corresponding Xtensa GDB; P4 requires RISC-V GDB.

If the decoder is missing, run **Decoder installieren.cmd**. After confirmation this separate installer downloads packages from PyPI into `.decoder`, without changing existing Arduino/Python packages. Analysis itself is offline. No administrator privileges or web server are required. You can also launch `python crash_viewer.py` from a prepared Python environment.

## Interpretation And Safety

P4 uses Espressif's structured RISC-V `analyze` report. ESP32/S3 use `info_corefile` for tasks, registers and backtraces. Additional messages appear under **Decoder-Ausgabe**. Missing ROM symbols may leave some frames unresolved; ROM files are not fetched. GDB autoload and Debuginfod are disabled.

Only open trusted files: these developer tools are not a sandbox. Limits are 2 MiB per dump, 512 MiB per ELF, and 180 seconds per analysis. Cancellation terminates only the viewer's own worker and child processes. Inputs remain unchanged.

Each analysis gets its own marked temporary workspace. The supervising process waits for the decoder and debugger to exit before removing it, including on errors, cancellation and timeout. Transient Windows locks receive bounded retries. Absolute paths and workspace ownership are checked before deletion; unrelated directories and input files are never removed. If external software still locks files after retries, the remaining path is reported. Force-killing the entire viewer, an OS crash or power loss can also prevent cleanup.

**Privacy:** dumps and reports can contain credentials and other private memory contents. Review before sharing. A saved dump may belong to older firmware; a backtrace shows the crash location, not necessarily the original cause of corruption.
