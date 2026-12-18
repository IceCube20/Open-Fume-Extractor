# RGB display watchdog investigation

Date: 2026-12-14. Investigation only; no firmware or installed SDK was changed.

## Scope and evidence

Reviewed the user-provided `DisplayModule_800x480_Render_CLI` and
`DisplayModule_P4_800x480_Render_CLI` folders, not a regenerated production build.
The original serial crash logs are no longer available. The handover describes:

- P4: one spontaneous `Interrupt wdt timeout on CPU0` during the FineTune tests.
- S3: `RTCWDT_RTC_RST` after explicitly requested render/tile reboots, without
  a documented spontaneous reset during the scroll benchmarks.

These are different failure classes and must not be treated as one defect.

The supplied application images and ELF files agree on these ELF SHA-256 values:

| Target | ESP-IDF in application image | ELF SHA-256 |
| --- | --- | --- |
| P4 | v5.5.5 | `4cfd9563d3cc1aa486f48fa161114c59142e5d2d354daf4ee8f7d538f3abfa67` |
| S3 | v5.4.1-1-g2f7dcd862a-dirty | `b7a3e4d32269efd5606d7eb27e1ea77f1678a19f5369d8c8361018b6c5f743d9` |

## P4: recovered core dump

With explicit permission, esptool 5.3.1 read COM15. Device identification matched
the display: ESP32-P4 revision 1.3, MAC `e8:f6:0a:e2:51:c1`.
The actual partition table was read and verified before reading the dump:

- Table: `0x8000`, 4096 bytes.
- Core dump partition: `0x7f0000`, 65536 bytes.
- Stored dump length: 21348 bytes; partition is not erased.

The offline Espressif esp-coredump 1.19.0 analysis reports an **exact ELF match**.
No flash-write or erase command was issued. Esptool loaded its temporary RAM
stub and reset the device; it resumed regular LVGL performance output afterward.
COM15 was released after a 12-second passive observation without a new panic.
This observation is not a long-term stability test.

Confirmed dump facts:

- Reason: `Interrupt wdt timeout on CPU0`.
- Crashed task: `IDLE0`, not the renderer or the RS485/WiFi task.
- PC: `0x4ff0377e`, `esp_cpu_wait_for_intr()` at `cpu.c:64`, immediately after
  the WFI instruction at `0x4ff0377a`.
- Call chain: idle hook -> idle task -> task wrapper.
- The analyzer reports the crashed stack within bounds. The task listing also
  shows substantial unused GUI, bus and WiFi stack space. There is no positive
  evidence of a stack overflow in this dump; this is not a proof against all
  possible memory corruption.
- IDLE1 is present, but its backtrace is not usable in this decode. Do not claim
  that both cores were independently confirmed in WFI from this dump alone.
- No hardware trace or peripheral register history is saved. In particular,
  the dump does not establish a backward SYSTIMER jump or the interrupt-mask
  history that caused the missing tick.

Relevant upstream report:
[ESP-IDF #18899 / IDFGH-18049](https://github.com/espressif/esp-idf/issues/18899).
It remains open at review time and includes P4 v1.3 reports with the same
idle/WFI interrupt-watchdog signature. Later comments describe timer-counter
anomalies, including observations on v3.2 and at a 1000 Hz tick. These reports
are a plausible lead, **not a confirmed diagnosis or an approved workaround**.

Do not disable WFI, modify SYSTIMER counters, disable PVT, remove the watchdog,
or raise its timeout based only on the matching symptom. The reviewed P4
configuration uses a 1000 Hz tick, a 300 ms interrupt watchdog and no automatic
power management; a simple "increase tick rate" explanation does not fit it.

## S3: missing upstream restart correction

The installed S3 QIO/OPI SDK header enables `CONFIG_SPIRAM_FETCH_INSTRUCTIONS`
and `CONFIG_SPIRAM_RODATA`. More importantly, disassembly of the **supplied ELF**
shows the old peripheral reset order in `esp_system_reset_modules_on_exit()`:

1. Reset SPI01/timers via SYSTEM register `0x600c0020`.
2. Reset GDMA afterward via `0x600c0024`.
3. Toggle EDMA reset afterward via `0x600c0044`.

Thus this conclusion does not depend on potentially stale SDK build folders.

Espressif subsequently corrected this ordering in the release/v5.4 commit
[`d75a7ada468138b9b094a4430c7d86e554ab8ad4`](https://github.com/espressif/esp-idf/commit/d75a7ada468138b9b094a4430c7d86e554ab8ad4),
committed 2026-11-17: stop DMA masters before resetting their memory bus.
For S3 it moves GDMA/SDIO and EDMA reset before SPI01 reset and also stops USB
OTG. The commit explains that an in-flight DMA can otherwise leave the bus in
an unknown state and hang the following boot. The supplied S3 binary lacks
this correction. The RGB/bounce path is still active when the CLI calls
`ESP.restart()`, making the correction relevant to the observed reboot path.

This is a concrete missing SDK fix and a strong test candidate, **not proof**
that it caused the reported RTC watchdog resets. A new complete reboot capture
is needed to distinguish a final-reset stall from a subsequent boot stall.
`RTCWDT_RTC_RST` alone cannot distinguish them. The old IDF restart code itself
arms the RTC watchdog for the final reset:
[pinned S3 restart source](https://github.com/espressif/esp-idf/blob/2f7dcd862a/components/esp_system/port/soc/esp32s3/system_internal.c).

The same upstream commit also corrects P4 shutdown ordering. It does **not**
by itself explain an interrupt watchdog firing while the P4 is normally idle.

## Next controlled tests

1. Preserve these ELF/BIN files and the recovered P4 core dump before further
   flashing. Core dumps may contain sensitive runtime data; do not publish them
   automatically or include the dependency directory in release packages.
2. S3: prepare an isolated SDK test with the official restart-order backport,
   preserving clocks, PSRAM XIP, render mode, rotation and the working renderer.
   Compare repeated ordinary/render/tile reboots against the unchanged binary,
   capturing the complete serial stream across each reset. No reset or flash
   on the S3 has been authorized or performed in this investigation.
3. P4: retain the exact binary for a longer passive capture, collecting both
   register dumps and the next core dump. A failure at idle warrants checking
   tick/timer behavior, but measurements must not repair or rewrite the clock.
4. A future diagnostic build can record requested reboot intent and startup
   stages to help distinguish voluntary resets from runtime panics. Keep the
   raw reset reason visible; never relabel a watchdog reset as harmless solely
   because a reboot was previously requested.

## Local artifacts

Private generated files under `tools/tests/build-checks/`:

- `display-watchdog-p4-20261214-partitions.bin`
- `display-watchdog-p4-20261214-coredump.bin`
- `display-watchdog-p4-20261214-core.elf`
- `display-watchdog-p4-20261214-decoded.log`
- `display-watchdog-p4-20261214-analysis.json`
- `display-watchdog-p4-20261214-analysis.log`
- `display-watchdog-p4-20261214-after-read.log`
- `display-watchdog-p4-20261214-evidence.zip`: matching P4 ELF/application BIN,
  raw dump, partition table and decoded findings, preserved independently of
  the Downloads folder. This archive is private too.
- `display-watchdog-python/`: isolated offline decoder dependencies, not an SDK
  replacement and not installed into the normal Python environment.

Decoder: `python -m esp_coredump --chip esp32p4 analyze --core <dump.bin>
--core-format raw --gdb <riscv32-esp-elf-gdb.exe> --json <report.json> <matching.elf>`.
Use the isolated dependency directory via process-local `PYTHONPATH`.
