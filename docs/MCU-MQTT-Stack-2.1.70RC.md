> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# MCU MQTT Stack Reduction - 2.1.70RC

## Evidence

The owner's `LOG ESP32P4 1.txt` contains a new 2.1.69 diagnostic run ending
in a stack protection fault on core 1, explicitly detected in task `mqtt`.
The stack pointer is `0x4ff6ef50`, 392 bytes below its lower bound
`0x4ff6f0d8`. The preceding snapshots report 1640 bytes of historical minimum
free MQTT stack. Heap integrity samples remain `ok=1`; this does not prove
that all possible memory overwrites are excluded.

The matching cached ELF has SHA-256
`7a5ff64c1601ef47f968cbabccceb56e9f0736e136e11dac8e72c0978cab38ed`.
ESP GDB 17.1 can read this ELF locally despite the separate GCC launch failure.
Its disassembly shows:

- `mqtt_publish_state()` reserves 2032 + 1104 = 3136 bytes on entry, before
  nested alarm and label builders run. DWARF identifies its 2600-byte `payload`.
- The faulting `_svfprintf_r` reserves another 1152 bytes; `snprintf` reserves
  176 bytes. The format-string pointer resolves to `0x%02X`.
- The log does not provide a complete application call chain. These observations
  establish the failing task and a substantial stack contributor, not every
  intermediate caller or proof that this change fixes every reset.

## Change

Move only the MCU-state JSON scratch array off the MQTT stack into a persistent
`OfePsramTextBuffer`. Reserve 2599 characters plus the terminator: exactly the old
2600-byte budget. Prefer PSRAM, fall back to internal RAM, and skip publication
safely if both allocations fail. Once reserved, reuse the allocation across ticks.
The buffer is owned by the existing serialized MQTT task; no new shared web
scratch or asynchronous buffer borrowing is introduced.

Keep the formatter, arguments, topics, truncation guard, cadence and unfinished
module-publish cycle unchanged. Keep the MQTT task at 8192 bytes, priority 1,
core 1. Do not change USB/SD, TLS, bus priorities or other task sizes.
The canonical S3 source is synchronized to both generated P4 profiles.

## Validation

`python tools/tests/mqtt_stack_native/run.py` compiles the actual production
MCU-state function and a reference differing only in scratch storage.
It checks byte-identical output, JSON parsing, LAN/WLAN, Unicode and escaping,
oversize rejection, disconnected startup, allocation failure/retry, PSRAM and
internal fallback, 200 reuses without further allocation, cadence and preservation
of an unfinished module cycle, for both 16- and 32-module profiles.

Python source guards pin the unchanged formatter and task allocation. The
existing native task-health, MQTT worker and storage regressions remain separate
checks. Host tests are not ESP target-build or hardware verification.

On 2026-11-27 the full Python suite ran 466 tests without errors or failures,
with one skipped. All six MQTT storage-mode/profile runs passed (24 JSON
messages parsed); task-health, MQTT publish-worker and USB/SD native regressions
passed. PoE, PRE-V3 and S3 diagnostic sketches were staged and byte/hash checked.

## Next Hardware Run

Use `tools/tests/prepare_crash_diagnostics.py --board poe` after source sync.
The versioned folder is `tools/tests/build-checks/crash-2.1.70-poe/`.
Its sketch enables the same temporary diagnostic mode, keeps HTTPS off and
does not overwrite the previous 2.1.69 reproduction. These local folders may
contain private configuration: do not publish them.

Compile for the owner's PoE V3.2 board with its existing matching settings.
Retain the exact new ELF and BIN. The local RISC-V GCC launch remains blocked
by Windows DLL relocation error 623; no 2.1.70 target binary or hardware fix is
claimed until compilation and the follow-up run succeed.

Compare MQTT minimum stack reserve and leave the normal MQTT/HA/bus workload
running beyond the prior approximately 11-minute failure. Capture the complete
serial log, any new fault and its ELF hash. A new target ELF is also needed to
measure the compiler's actual reduced frame size. Do not erase configuration,
repartition, enlarge all stacks or change the workload merely for this test.
