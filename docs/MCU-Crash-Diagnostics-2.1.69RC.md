> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# MCU Crash Diagnostics - 2.1.69RC

Follow-up: the new hardware log identifies the MQTT task. See
[MQTT stack reduction in 2.1.70RC](MCU-MQTT-Stack-2.1.70RC.md) for the evidence,
narrow change and pending hardware verification. The notes below describe the
original 2.1.69 diagnostic preparation.

## Purpose

The owner supplied a sporadic, idle-time stack-overflow report from the P4 PoE
running 2.1.68RC-Developer. It predates the USB/SD rate display. Its task name is
empty; this does not establish which task exhausted its stack, nor rule out a
memory overwrite. No causal fix is claimed by this diagnostic build.

The exact Arduino-cache ELF was found and matched the reported SHA-256 prefix:
`c71bcba705a2e9d918b50705d47b9f04c2d8d0d450f498b918f0743f8eeb9e9b`.
ELF symbol-table inspection maps core 0 to `panic_abort` / `vTaskSwitchContext`
and core 1 to `_svfprintf_r` / `snprintf`. The format string on core 1 is
`0x%02X`; neither the other core's formatting function nor the panic handler is
proof of the offending application task. The native RISC-V decoder/compiler
currently fails to launch locally with Windows DLL relocation error 623.

## Isolation

`OFE_CRASH_DIAGNOSTICS_ENABLE` defaults to **0**. Normal firmware creates no
diagnostic task or buffers, registers no task names and runs no additional heap
checks. The dedicated local test sketch enables the flag globally, including
separate translation units. HTTPS remains off. Existing task stack sizes, storage
blocks, SD/USB clocks and bus priorities are unchanged.

Only the test build adds a 6144-byte priority-1 diagnostic task on core 1 and
fixed, bounded task/name/warning tables (64 entries each). There is no per-sample
allocation, filesystem logging, custom overflow hook or kernel/SDK patch.
Sampling is temporary diagnostic overhead, not a performance release.

## Data

- Every 5 seconds: take the FreeRTOS task-state snapshot and check each task's
  lifetime minimum free stack. Warn at 1024 bytes, critical at 256 bytes; repeat
  only for a stronger threshold or at least 128 fewer bytes of reserve.
- On the first snapshot and every 30 seconds: print the table, task IDs, TCB and
  stack-base addresses, affinity, priority, state, stack reserve and snapshot time.
- Every 30 seconds: check heap integrity without allocator-internal printing;
  report the result and elapsed time. If corruption is found, print the error and
  stop further diagnostic probes. Do not attempt to recover or format media.
- Capture current loop/web/MQTT context plus the last nonempty context. Loop
  breadcrumbs distinguish commands, module OTA, scheduler, logic and maintenance.
  This is shared application context, not a backtrace or per-system-task history.

A low stack warning is evidence of little measured reserve, not proof of a bug.
An unpinned task is reported as core `-1`. Snapshot capacity exhaustion is reported
explicitly; no partial/uninitialized task data is consumed. Millisecond interval
checks are wrap-safe.

## Task Name Lifetime

The SDK warns that a snapshot's `pcTaskName` can become invalid after deletion.
The monitor never dereferences those pointers or calls APIs on saved task handles.
Instrumented OFE task entries register **their own** names while alive; a bounded synchronized
table keys the copy by both TCB address and task number, so address reuse cannot
mislabel a new task. USB/MSC, HTTP, MQTT/publishing, LEDs, heap diagnostics and P4 BLE
task entries register when running. Stable idle/timer tasks have explicit aliases.
The shared S3/display BLE implementation is intentionally unchanged; its tasks
fall back to numeric identification in this first diagnostic build.
Other SDK tasks are printed as `<system>` with unique IDs/addresses, not unsafe
guessed names. Short-lived tasks entirely between samples may not be observed.

Kernel semantics were reviewed against the pinned
[ESP-IDF v5.5.5 FreeRTOS source](https://github.com/espressif/esp-idf/blob/v5.5.5/components/freertos/FreeRTOS-Kernel/tasks.c).
In particular, suspending only the calling core is not used as a lifetime lock
around another task's name. Snapshot internals still briefly take the kernel lock;
their measured cost is reported rather than assumed to be zero.

## Build And Capture

First synchronize the generated normal profiles:

```powershell
python tools/boards/prepare_master_p4.py --poe
python tools/boards/prepare_master_p4.py
```

Create a separate local diagnostic sketch:

```powershell
python tools/tests/prepare_crash_diagnostics.py --board poe
```

Use `p4` for PRE-V3 or `s3` for MCU-S3. The script never overwrites an existing
diagnostic folder; `--check` verifies it without modifying files. It preserves the
normal sketch and its build options. The diagnostic folder can contain private
board configuration and must **not** be published. Its build options contain:

```text
-DOFE_CRASH_DIAGNOSTICS_ENABLE=1
-DOFE_WEB_HTTPS_ENABLE=0
```

Compile that isolated sketch with the same matching board/revision settings as
the working MCU. Keep its exact `.elf` and `.bin`; a different build cannot decode
the next crash reliably. Do not erase settings or repartition merely for diagnostics.
The optional image checker requires `--crash-diag` and never marks such an image
as allowed for release distribution.

After installing, open serial at 115200 baud and confirm:

```text
OFE_CRASH_DIAG:v1;sample-ms=5000;heap-ms=30000;tasks=64;
[CRASH DIAG] ...
[STACK DIAG] ...
[HEAP CHECK] ok=1 ...
```

Capture from boot through the next panic and reboot, including all `[STACK WARN]`,
`[STACK CRIT]`, `[CRASH CONTEXT]`, `[HEAP CHECK]` and the ELF checksum. Leave the
workload unchanged initially: normal bus, HA/MQTT and idle operation, not a storage
benchmark at the same time. No task reserve is automatically enlarged.

## Validation Status

Native tests exercise the actual monitor and registration header with controlled
RTOS/heap/serial APIs. They deliberately supply invalid snapshot-name pointers,
check fixed capacity, task identity reuse, warning transitions, timer wrap,
heap-failure stopping, task-creation failure and the disabled build. Hardware
reproduction and the full ESP firmware build remain separate requirements.

On 2026-11-27, validation passed:

- 463 Python tests, no failures, one skipped.
- Native policy, disabled/enabled production monitor, and cross-translation-unit
  name registration tests.
- Existing native USB streaming, actual HTTP upload callbacks, SD multi-drive
  transitions, USB census and MQTT publish-worker regressions.
- Separate PoE, PRE-V3 and S3 diagnostic sketches staged and byte/hash checked.

The RISC-V compiler `--version` launch itself failed with Windows error 623.
No full ESP firmware build, signed diagnostic image, device flash or publication
was performed. The isolated sketch must be compiled with a functioning toolchain
before hardware use; native test success is not ESP target-build verification.
