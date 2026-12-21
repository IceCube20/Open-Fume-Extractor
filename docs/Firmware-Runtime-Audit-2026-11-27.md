> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Firmware Runtime Audit 2026-11-27

## Scope And Status

Review of canonical MCU-S3/shared MCU-P4 sources, the four display variants,
Fan/IO, Fan/IO Pro, JBC FAE, JBC USB, Weller, Universal RS232 and Modbus RTU.
Focus: stack use, allocation failure, ownership, concurrency and bus blocking.
Generated release copies, old backups and diagnostic snapshots are excluded.
This document records the original review, before implementation. The prioritized
module/display fixes and their validation are tracked in
[Firmware Reliability Fixes](Firmware-Reliability-Fixes-2026-11-27.md).
Findings below describe the reviewed baseline, not the current fix status.
The final two targeted areas are implemented in
[Detail Snapshots And UART TX](Firmware-Detail-Uart-Fixes-2026-11-28.md).
Private configuration, installed dependencies and MCU diagnostic snapshots remain
unchanged.

P1 denotes a high-priority fault path; P2 denotes a bounded correctness or
availability issue. Source-verified means that the control flow establishes the
defect under the stated condition. It does not mean a hardware crash was observed.
No additional stack overflow was established beyond the earlier MQTT failure.

## High Priority Findings

### OTA Session Ownership Is Lost On A Repeated Start

Affected: all seven non-display module firmwares.

| Source under Module | Physical line |
| --- | ---: |
| FanIoModule/FanIoModule.ino | 701 |
| FanIoProModule/FanIoProModule.ino | 889 |
| JbcBusModule/JbcBusModule.ino | 1132 |
| JbcUsbModule/JbcUsbModule.ino | 9179 |
| WellerZeroSmogModule/WellerZeroSmogModule.ino | 838 |
| UniversalRs232Module/UniversalRs232Module.ino | 1357 |
| ModbusRtuModule/ModbusRtuModule.ino | 843 |

**P1, source-verified.** Once an update has accepted data, another firmware BEGIN
calls `Update.begin()` on the running session. Installed Arduino-ESP32 3.3.12
`libraries/Update/src/Updater.cpp:206` returns false without releasing the old
session. The module then clears `fw_update_active`; explicit abort and timeout
cleanup depend on that flag and skip `Update.abort()`. Later starts stay busy.
JBC USB lacks even the zero-offset duplicate guard, so a duplicate initial start
is sufficient there. The retained SDK buffer is 4096 bytes: this is stranded
ownership, not another 4096-byte leak on every retry.

Corrective direction: preserve ownership on rejection, define duplicate/restart
semantics explicitly, and ensure abort/timeout can release every owned session.
Test duplicate starts before and after data, failed starts and abort/retry.

### JBC USB Timeout Does Not End Transfer Ownership

**P1, source-verified API-contract violation.**
`Module/JbcUsbModule/JbcUsbModule.ino:398`, `:427` and `:504` submit a USB transfer,
wait on a semaphore with a software deadline, then unconditionally call
`usb_host_transfer_free()`. On timeout there is no cancellation and completion
barrier. The installed SDK's `usb_types_stack.h:175` marks `timeout_ms` unsupported;
`usb_host.h:607` prohibits freeing an in-flight transfer. A delayed completion can
also signal the shared semaphore during a later operation. Exact SDK failure or
crash behavior is not established by this review.

Corrective direction: explicit transfer lifetime, endpoint cancellation/drain
and completion-specific state; release only after ownership returns. Do not
replace this with an unbounded wait that holds the module-state mutex.

### Modbus Failsafe Off Is Not Sent During OTA

**P1, source-verified.** `Module/ModbusRtuModule/ModbusRtuModule.ino:2249`
implements output OFF by queueing writes. Its loop at `:2665` calls the failsafe
check during OTA but does not run `profile_poll_tick()`, which drains that queue.
If a configured output was active and MCU traffic stops, the eight-second
failsafe queues OFF but cannot transmit it until OTA stops. The ordinary OTA
inactivity timeout is 30 seconds; continued traffic can extend the update.

Corrective direction: a defined safe transition before OTA, with confirmed
delivery or an explicit failure, and a bounded safety-write path during OTA.
Normal polling and arbitrary queued ON writes must not simply be resumed.

### Display Numeric Editor Can Retain A Deleted Widget

**P1, source-verified.** In the QSPI sketch, `:3113` captures
`ui_numeric_source`; `src/OfeDisplayControlsUi.inc.h:18` cleans its parent when
module detail type/capabilities/control signature change. That rebuild does not
close the numeric overlay or clear the captured pointer. Confirmation writes
through it at `DisplayModule_320x480.ino:3106`. A non-null pointer is not proof
that the LVGL object still exists. The theme-rebuild path already closes editors
and is not the trigger identified here.

Same confirmation sinks: ST7796 `:3030`, S3 RGB `:3444`, P4 display `:2993`.
Corrective direction: cancel the editor before deleting its source, and bind
editor actions to a stable module/field identity rather than widget lifetime.

### Displays Continue After Required Cache Allocation Fails

**P1, source-verified conditional null write.** All four display initializers log
failed persistent cache allocations but continue. A later module-detail handler
dereferences `detail_parse_scratch_psram` without checking it. QSPI initializer:
`:902`; write: `:9985`. Equivalent writes are ST7796 `:9841`, S3 RGB `:10460`,
P4 `:10005`. The RGB variants also have dynamically allocated OTA staging used
without a pointer check at S3 RGB `:532` and P4 `:529`.

Corrective direction: propagate initialization failure into a defined degraded
state; reject affected requests before dereferencing. Do not put these large
cache objects back on the task stack as an emergency fallback.

## Other Source Findings

- **P2, display command mailbox race, all four displays.** QSPI producer at
  `:3066` writes event type and value separately; bus consumers read them and
  unconditionally clear after send (`:8287`, `:9550`). GUI and bus tasks have no
  shared synchronization for this mailbox. A newly queued event can be cleared
  unsent, or a type can be paired with the previous value. Use an atomic take or
  bounded queue with explicit coalescing rules, not two independent stores.
- **P2, display selected-detail concurrent writers.** QSPI navigation clears and
  populates the selected record at `:4464`; bus publication replaces it at
  `:9947`. The same design exists in all four displays. An outstanding reply
  interleaved with navigation can mix one module's data with another identity.
  Use versioned/address-checked publication or synchronized snapshots.
- **P2, Universal binary parser reads past an incomplete prefix.**
  `UniversalRs232Module.ino:472` and `:535` advance past a hex prefix and read two
  further characters without checking both exist. A prefix at the string end
  can cause an out-of-bounds read. No overwrite or observed crash is claimed.
- **P2, Universal/Modbus UART write blocks OFE dispatch.** `LOCAL.write/flush`
  run under the shared module-state mutex (`Universal:1172`, `Modbus:732`). At
  supported 300-baud 8N1, 190 raw bytes require about 6.33 seconds of wire time.
  A separate RS485 worker cannot bypass that mutex. Move serial progress outside
  the shared-state critical section using bounded, owned requests.
- **P2, Modbus raw line can report OK without sending.** `:742` has a 96-byte
  transmit buffer; checksum append can fail, but its caller at `:1232` still
  reports success. Propagate transmit/checksum rejection to the command result.
- **P2, JBC USB ignores task-creation failures.** `JbcUsbModule.ino:865` ignores
  both event-task creation results and reports host-ready. Handle partial startup
  failure, teardown and retry explicitly.
- **P2, JBC USB holds state mutex through USB waits.** `:9423` onward holds
  `StateGuard` across polling/protocol calls that can wait 1200 ms per control
  operation. This blocks OFE handlers needing the same mutex.
- **P2, Fan/IO Pro does not release I2C before pin reassignment.** `:557` calls
  `Wire.begin(new pins)` without `Wire.end()`. Installed Wire returns early for
  an initialized bus, leaving old pins while configuration reports the new ones.
- **P2, installed NeoPixel dependency loses its mutex on RMT init failure.**
  Local Adafruit_NeoPixel 1.15.6 `esp.c:81` returns from inside the acquired
  `show_mutex` without its release at `:111`. This affects module status LEDs
  using that installed backend, not the MCU's separate status transport. Record
  a dependency-specific fix/pin separately; no global library was changed.

## Stack And Heap Work Still To Measure

MCU descriptor helpers still use 1024-byte local lines. In the matching 2.1.69
PoE ELF (SHA-256 `7a5ff64c1601ef47f968cbabccceb56e9f0736e136e11dac8e72c0978cab38ed`),
GDB reports 1392 bytes for `mqtt_main_input_options_extra`, 1344 for
`mqtt_main_input_label` and 1328 for `mqtt_module_provides_extractor_output`.
The first two can nest. These are compiled frame measurements from that ELF,
not proof of another overflow or measurements of the new 2.1.70 ELF.
Prefer the existing span-based descriptor parser to repeated full line copies
and temporary String fields, with wire-compatibility tests.

Display bulk WiFi receive/ACK send has two nested 1080-byte arrays plus caller
objects and crypto/network frames. Bus tasks default to 8192 bytes, GUI to 16384,
WiFi/pairing workers to 6144. Source-local byte sums are not actual compiled
high-water marks. Measure before changing their stack budgets.

USB per-request transfer allocation and descriptor parsing create allocator
churn, but this review does not demonstrate cumulative leakage or fragmentation.
Virtual LED DMA buffers are reused during animation; their large members and
module descriptor buffers are not automatic stack arrays. Do not enlarge every
task or replace all dynamic allocation indiscriminately.

## Validation And Current Hardware Observation

Existing native tests were rerun successfully:

- `python tools/tests/check_local_bus_native.py`: production Universal polling
  and shared diagnostics, timeout/debounce/recovery/wrap behavior.
- `python tools/tests/check_fanio_led_native.py`: both module configurations,
  render bounds, all effects and 128 pixels, DMA transport failure/ownership
  paths, task-allocation failure and MCU 32-state bank decoding.

Logs: `tools/tests/build-checks/runtime-audit-localbus.log` and
`runtime-audit-fanio.log`. These tests do not exercise the new findings above.
The new fault paths remain source-reviewed, not target-compiled or hardware-
reproduced in this audit. The local GNU toolchain launch limitation remains.

The owner's new 2.1.70 snapshot reports MCU uptime 3h 2m, nine reachable modules,
28 MQTT messages/s with zero failed publications, CPU 35%, loop maximum 14 ms,
free heap 290 KB, largest block 236 KB and minimum free heap 157 KB. This is
encouraging relative to the earlier approximately eleven-minute MQTT crash.
One snapshot does not prove long-term absence of leaks or supply the new MQTT
stack high-water mark. The existing device-link/RPM alarms are separate from
MCU stability; an active output requesting 100% with zero RPM still warrants
checking whether tachometer feedback is expected on the test setup.

Prioritize OTA ownership, USB transfer lifetime, display cache/editor lifetime
and Modbus safe OFF first. Keep changes separate from the running diagnosis70
comparison, then address command/snapshot synchronization and blocking IO.
