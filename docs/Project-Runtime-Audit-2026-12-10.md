> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Project Runtime Audit, 2026-12-10

## Kurzfassung

Eine weitere projektweite, risikoorientierte Pruefrunde nach den bisherigen
[Laufzeitkorrekturen](Firmware-Runtime-Audit-2026-11-27.md) und dem
[WLAN-Reihenfolge-/Retry-Fix](WLAN-Display-Order-Retry-2.1.84RC.md).
Vier konkrete Fehlerpfade sind gezielt korrigiert: Modul-OTA-Laengen und
Fehlerbereinigung, Display-Modullisten-Grenzen, begrenzte lokale UART-Arbeit
und unveraenderter Laufzeitzustand bei abgelehnten seriellen Einstellungen.

Das ist kein pauschaler Rewrite und keine Bestaetigung, dass alle denkbaren
Fehler beseitigt sind. MCU, private Konfiguration, SDK, Bibliotheken und
HA-Integration bleiben in dieser Runde unveraendert. Keine Veroeffentlichung
und kein Flashvorgang. Vollstaendige Firmware-Builds/Links und Hardwaretests
stehen noch aus.

## Coverage And Unchanged Boundaries

Canonical sources only: MCU-S3/shared generated P4 variants, four displays and
the seven non-display modules. Old backups and public release mirrors are not
edited. Selected Web/API/MQTT, storage, audio and HA paths were inspected; their
existing regression tests were retained. This is a risk-based source review,
not an exhaustive security certification or line-by-line verification of every
frontend/vendor component.

Existing command handoff keeps borrowed request/payload storage alive until
completion. MQTT transfer ownership, PSRAM text buffering, JBC USB transfer
lifetime, fixed LED DMA buffers, local UART TX ownership and display detail
snapshots retain their existing mechanisms. No task priorities, wire formats,
network buffer counts, HTTPS defaults, timeout budgets or UI layout change.

## Fixed Findings

### P1: Display List Name-Length Read Outside The Packet

All four list decoders checked eight remaining bytes after a variable firmware
suffix, then consumed caps (4), uptime (4) and name length (1). A suffix that
ended exactly eight bytes before payload end therefore permitted a read past
the declared packet; at MAX_PAYLOAD it could read past the fixed payload array.
This is a source-verified conditional out-of-bounds read, not an observed crash.

Both legacy inline list parsing and dedicated list-page decoding now require
nine bytes. Dedicated version-1 pages also get a bounded full structural pass
before changing totals, cursors, summaries or expected-module state. Truncated
second entries cannot partially publish the first entry. The pass checks counts,
page range, suffix/name lengths and exact page consumption. Normal MCU list
pages keep the same format, including large total counts, truncation into local
display capacity and foreign-update placeholders.

The legacy inline list path receives the missing-byte boundary correction;
this does not claim whole-status atomic publication for that older format.

### P1: Module OTA Finalization Ignored The Announced Length

All seven non-display modules previously used Update.end(true) without checking
their received offset against a known BEGIN size. The SDK's normal image checks
still existed; this was missing transfer-contract validation, not proof that
arbitrary corrupt images would boot. A flush/end failure could also retain the
SDK session until explicit abort or the inactivity watchdog.

Known-size transfers now reject an overflowing chunk before staging/writing it,
require exact nonzero completion and use strict SDK finalization. Duplicate
offset arithmetic uses subtraction instead of potentially wrapping addition.
Write/end failure aborts owned resources immediately. A subsequent BEGIN can
start without waiting for a reboot/watchdog. Existing unknown-size BEGIN remains
supported, but empty completion is rejected. Modbus safe-OFF admission and debt
retention remain unchanged.

Display OTA already checked declared completion size and did not need this
non-display finalization change. This is not a redesign of signed-image policy
or a cryptographic authentication layer for the physical RS485 bus.

### P2: Unbounded UART RX Could Hold The Shared State Lock

Universal RS232 and Modbus drained LOCAL.available() until empty under StateGuard.
With a continuously replenished input, that work had no fixed upper bound and
could delay OFE dispatch, failsafe maintenance and other loop work.

Each call now processes at most 256 bytes. Parser contents and ordering survive
the next tick. Pending driver bytes are not mistaken for an idle packet boundary;
fixed/length-framed binary modes retain their framing. There is no new queue,
heap allocation, artificial byte delay or longer timeout. This bounds worst-case
RX work; it does not promise a lower idle CPU percentage or immunity to driver
overrun if input exceeds processing capacity.

### P2: Rejected Serial Settings Partially Changed Live State

Universal/Modbus SAVE_CONFIG updated names, checksums, framing and sometimes baud
before validating later fields. For example, a valid checksum/frame followed by
an invalid baud/slave could return BAD_VALUE while the live parser had already
changed, without restarting the actual UART.

Fallible values are staged in small fixed local arrays/scalars, then committed
after validation. Names are copied only after those checks succeed. Malformed
numeric suffixes, negative baud/slave values and failed String reservation are
rejected without publishing partial settings. Legitimate Modbus poll interval
clamping is retained. The change adds no heap snapshot; the existing cold-path
String parsing remains. It does not make multiple Preferences writes atomic or
add persistence-error reporting to save_profile_config().

## Source Versions

| Application | Version to compile |
| --- | --- |
| MCU-S3 / MCU-P4 / MCU-P4-PoE | unchanged 2.1.84RC, local Developer suffix as configured |
| Fan/IO | 1.1.85RC |
| Fan/IO Pro | 1.1.81RC |
| JBC FAE | 1.1.76RC |
| JBC USB | 1.1.92RC |
| Weller | 1.1.90RC |
| Universal RS232 | 1.0.86beta |
| Modbus RTU | 1.0.73beta |
| QSPI 320x480 | 1.4.50RC |
| ST7796 320x480 | 1.0.60RC |
| RGB S3 800x480 | 1.4.66RC |
| P4 800x480 | 1.0.29RC |

P4 display generation and the RGB SRAM trial are synchronized. MCU generation
and public release contents remain unchanged. All eleven module/display source
versions change; the MCU need not be rebuilt again solely for this round.

## Validation Results

- Python discovery: 502 tests, 501 passed and one skipped.
- All 13 native suites in `python tools/tests/check_runtime_audit.py` passed.
- Actual production OTA functions, all seven modules: short/oversized/empty and
  unknown-size completion, duplicate/wrap boundaries, write/end failure, retry,
  session ownership and Modbus safe OFF.
- Actual Universal/Modbus RX/config handlers: continuous/backlogged input,
  batch/order preservation, read error, idle/fixed framing, timer wrap,
  rejection without state mutation, valid commit and reservation failure.
- Actual dedicated list handlers, all four displays: every truncation of a
  multi-entry page, long suffix/name, the exact 192-byte missing-name-length
  case, count/range/version/trailing data, unchanged cache on rejection,
  capacity and OTA placeholders.
- Existing native LED, I2C, local bus/TX, JBC USB, display allocation/editor,
  mailbox/detail exchange and MCU/display WiFi regressions passed.
- Installed ESP board/SDK syntax checks passed for all seven module sketches,
  all three S3 display sketches and the generated P4 display sketch.

Repeat commands, from the project root:

```text
python -m unittest discover -s tools/tests -p test_*.py
python tools/tests/check_runtime_audit.py
python tools/tests/check_module_board_syntax.py
python tools/tests/check_display_board_syntax.py
python tools/tests/check_display_gui_p4_syntax.py --cache <existing-P4-build-cache>
```

The syntax runners need installed matching toolchains/cached compiler flags.
They write only test inputs, not the owner's cached firmware or dependencies.
Native tests use controlled SDK/IO substitutes. No full target link, on-device
CPU/heap comparison, electrical bus test or long-running soak was performed.

## Remaining Work And Performance Candidates

1. **Cross-task read snapshots (follow-up implemented).** See
   [Task Status Snapshots 2.1.85RC](Task-Status-Snapshots-2.1.85RC.md) for the new
   Browser/HA/MQTT status and display status/summary ownership boundaries,
   retained PSRAM cost, tests and remaining specialized paths. Original finding:
   MCU Web/MQTT consumers still read registry and
   scheduler records while the loop can mutate/compact them. Display status and
   summary caches likewise retain direct GUI/transport sharing outside the
   already protected detail snapshot and event mailbox. Concrete starting points:
   `ModuleRegistry.cpp` upsert/remove/sort, `WebStatus.inc.h` build_state_json,
   and display handle_display_status/handle_display_module_list versus GUI readers.
   Consistency/ownership need a dedicated design and concurrency tests. No new
   hardware crash is attributed to these paths. Do not solve it by holding a
   global bus/state mutex through JSON serialization, network IO or rendering.
2. **Cold configuration persistence.** The above staging protects validation
   rollback, not multi-key NVS power-loss atomicity. Profile save/restart paths
   should eventually propagate persistence/driver errors rather than assuming
   every Preferences or UART restart succeeded.
3. **Measure before broader performance refactoring.** Capture per-task stack
   minima, free/largest internal heap, scheduler maximum and HTTP serialization
   cost with 16/32 modules, MQTT and HA/browser clients. Topology changes copy
   large PSRAM-backed records; immutable compact read snapshots are a candidate,
   not a measured improvement from this change. Preserve protocol/failsafe
   timing and avoid per-tick allocation or global lock contention.

Normal OTA, interrupted OTA and a new update after failure should be exercised
on representative hardware before release, together with local ASCII/binary
stations, Modbus commands/readback and display navigation under live traffic.
