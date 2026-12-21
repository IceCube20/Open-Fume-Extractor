> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Firmware Reliability Fixes 2026-11-27

Follow-up to [the runtime audit](Firmware-Runtime-Audit-2026-11-27.md).
The subsequent [2026-11-28 corrections](Firmware-Edge-Fixes-2026-11-28.md)
address three more findings and supersede the versions for those three modules.
These changes are in the canonical `Module/` sketches. No ESP target builds,
flashing or publication were performed. The owner will compile the firmware.
MCU sources and all three 2.1.70 diagnostic snapshots remain unchanged and pass
their snapshot checks. Private configuration and installed SDKs are unchanged.

## Implemented

### Module OTA Ownership

All seven non-display modules preserve an existing update when another BEGIN
arrives. Only a same-size duplicate before the first accepted byte is idempotent.
After data, another BEGIN returns BUSY without changing progress or ownership.
Abort and the inactivity watchdog also clean an SDK session retained after an
earlier failure, even if the application active flag has already been cleared.

### JBC USB Lifetime

Control, TX and RX have separate persistent transfer owners and completion
barriers. A software timeout no longer frees an in-flight transfer or lets a
late callback complete a different request. Bulk cancellation and deferred close
run in the USB worker; RX is not resubmitted from its callback during teardown.
Transfer free, interface/device close and partial-startup cleanup are checked.
Workers are parked until startup is complete; a partial task-creation failure
cannot leave an untracked active worker.

If the SDK never returns a transfer, its fixed resources remain owned and USB
stays disabled until completion or restart. EP0 is not cancelled through bulk
endpoint APIs. This is a bounded fail-closed state, not automatic recovery from
every possible USB/device failure. Existing protocol waits under the module-state
mutex are still a separate audit item.

### Modbus OTA Safe Transition

Before flash begins, known-active output roles and in-flight output writes are
handled through a dedicated OFF queue. Normal queued ON writes are discarded;
local entity/raw-UART and profile/config mutations are rejected while OTA or the
safety queue owns the local bus. Never-active offline profiles do not require an
OFF transaction merely to start an update.

Preflight has a two-second budget plus one existing eight-byte UART flush.
If it cannot finish, flash is not started, BEGIN returns BUSY and pending OFF
writes remain scheduled. Slow links with many active outputs can therefore
reject an update rather than skip the safety transition. Success means OFF
frames reached the UART wire, not a device ACK or verified physical OFF.

### Display Allocation And Editor Lifetime

All four displays check required persistent caches. Failure produces a boot
error and prevents GUI/bus consumers and the normal loop from using missing
caches. Recovery requires resolving the allocation problem and restarting; no
large stack fallback is introduced. RGB OTA staging remains optional for normal
display operation, but an update is rejected before ownership changes if that
staging allocation is missing.

Before rebuilding detail controls, an editor whose source belongs to those
controls is cancelled. Unrelated Home editors remain open. Editor pointers are
cleared before deleting the overlay, including reentrant deletion callbacks.

## Source Versions To Compile

| Sketch directory under Module | Version |
| --- | --- |
| FanIoModule | 1.1.82RC |
| FanIoProModule | 1.1.77RC |
| JbcBusModule | 1.1.72RC |
| JbcUsbModule | 1.1.87RC |
| WellerZeroSmogModule | 1.1.86RC |
| UniversalRs232Module | 1.0.80beta |
| ModbusRtuModule | 1.0.67beta |
| DisplayModule_320x480 | 1.4.43RC |
| DisplayModule_ST7796_320x480 | 1.0.53RC |
| DisplayModule_800x480 | 1.4.59RC |
| DisplayModule_P4_800x480 | 1.0.22RC |

P4 display generation and the RGB SRAM trial were synchronized. They are not
the immutable MCU crash-diagnostic snapshots.

## Local Validation

- Python discovery suite: 469 tests, successful, one skipped.
- `check_module_ota_native.py`: actual extracted OTA functions, all seven
  modules; duplicate/restart/failure/abort/timeout and Modbus safety regressions.
- `check_jbc_usb_native.py`: 27 cases against production USB code/helpers,
  including late callbacks, cancellation/free/close failures and partial startup.
- `check_display_reliability_native.py`: production allocation/editor paths in
  all four displays, plus RGB staging failure and OTA paths.
- Existing local-bus and Fan/IO LED native suites: successful.
- Display-fault native suite and P4/RGB-trial generator checks: successful.
- MCU-S3, MCU-P4 and PoE 2.1.70 diagnostic snapshot checks: successful.

Native tests use controlled SDK/RTOS/device substitutes. They do not replace ESP
target compilation, hardware USB disconnect/reconnect, interrupted OTA testing,
Modbus output checks, or long-running stack/heap measurements.

## Still Open

Display mailbox/detail publication synchronization, Universal incomplete-prefix
parsing, blocking local UART/state-mutex work, Modbus raw-command result reporting,
Fan/IO Pro I2C pin reinitialization, and the installed NeoPixel dependency failure
path remain separate audit items. No claim is made that every audit finding or
every possible stack/heap problem is resolved.

The list above records the status on 2026-11-27; see the linked follow-up for
the parser, raw-command reporting and I2C corrections implemented the next day.
