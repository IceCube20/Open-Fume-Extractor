> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Task Status Snapshots, 2026-12-10

## Umfang / Scope

MCU-S3, MCU-P4 PRE-V3 und MCU-P4 PoE haben getrennte Lesekopien fuer die
Statusantworten an Browser/HA und die MQTT-Veroeffentlichung. Alle vier Displays
trennen DisplayStatus, Moduluebersichten und gelernte/erwartete Module zwischen
Transportmodell und GUI-Kopie. Das bestehende Detail-Exchange bleibt erhalten.

Dies schliesst den Status-Snapshot-Punkt aus dem
[Runtime-Audit](Project-Runtime-Audit-2026-12-10.md) fuer diese Lesepfade.
Es ist keine Behauptung, dass saemtliche globalen Konfigurations-, Diagnose-,
Trace-, Update- und GUI-Hilfsvariablen des Projekts damit synchronisiert sind.
Insbesondere direkte Control-/Diagnose-Endpunkte, rohe Trace-Ringe und die
separaten Display-Universal-/Home-Detailcaches haben weiterhin ihre eigenen
Lebenszyklen und sind nicht Bestandteil dieses neuen Statusmodells.

## MCU Ownership And Cost

- The loop owns capture and services atomic publication requests after control
  commands, before the next OTA/background operation. Snapshot requests do not
  borrow queue/stack storage and do not wait indefinitely for the owner loop.
- Web and MQTT each retain an independent registry, extractor state and
  read-only scheduler model. Each scheduler references its own copies, never
  the live registry/extractor. Bus locks, callbacks and trace storage are not
  copied. Const accessors prevent accidental mutation of a reader's model.
- JSON formatting, MQTT publishing and socket work run after capture without
  holding a live bus/state lock. Nested helpers reuse the outer generation.
  MQTT captures before taking its configuration lock to avoid owner-loop lock
  inversion in HTTP fallback.
- Models are allocated once, lazily in PSRAM, not on task stacks. Registry
  storage is retained and bounded by MAX_MODULES. Two extra registry tables cost
  approximately 736 KiB on S3 / 1472 KiB on P4, plus scheduler/model overhead.
  This trades PSRAM for explicit ownership; it does not reserve extra large
  internal-RAM buffers or promise zero extra copy cost.
- Unchanged valid descriptors retain their owned strings. Invalid descriptors
  are represented by an empty string; only metadata/live suffixes are copied.
  Identity, CRC and descriptor timestamp changes force a full descriptor copy.
- After 50 ms, or after a successful queued control, a reader requests the next
  generation. Its current complete view remains usable while publication is
  pending, including during long OTA ACK waits. The owner never overwrites an
  active reader. Data may therefore be older than 50 ms when the owner is busy;
  this is a freshness target, not a hard data-age guarantee. No wire protocol or
  network polling interval changed.
- Initial warmup or contention with a publisher waits at most 50 ms, then fails
  the read: HTTP returns 503 and MQTT skips that pass. An allocation failure has
  the same safe initial behavior. There is no fallback to concurrently changing
  live data. Single-task/loop callers use their already owned live records.
- Module publish cycles store UIDs instead of registry indices. Compaction or
  sorting cannot silently substitute another module during a cycle.

## Display Ownership And Cost

- The transport modifies its own fixed-size status/summary model while handling
  a frame. GUI tries to copy a complete generation without waiting. If transport
  is busy, the previous GUI view and redraw requests remain intact.
- Deferred redraw bits travel with the model, not ahead of its publication.
  The GUI takes the bits after pulling the corresponding data, then releases
  the snapshot mutex before any LVGL calls, rendering or network/flash work.
- A GUI session reset or dismissal of a completed update is requested through
  atomic mailboxes. It never writes the transport's status directly; dismissal
  checks the observed target/progress before clearing it.
- The additional fixed transport aggregate is a few KiB, allocated once in
  PSRAM. GUI hot data stays internal-preferred (RGB) / static (small displays).
  Required snapshot/mutex allocation failures follow the existing fail-closed
  cache boot path. Last-MCU time is an atomic scalar.
- No task priority, display timing, panel path, RS485 timeout budget or layout
  changed. Whole legacy status packets are not newly validated atomically;
  snapshot publication is an ownership boundary, not a new protocol validator.

## Versions To Compile

| Application | Version |
| --- | --- |
| MCU-S3 / MCU-P4 / MCU-P4-PoE | 2.1.85RC, local Developer suffix preserved |
| QSPI 320x480 | 1.4.51RC |
| ST7796 320x480 | 1.0.61RC |
| RGB S3 800x480 | 1.4.67RC |
| P4 800x480 | 1.0.30RC |

Other modules do not need rebuilding solely for this follow-up. P4 generators
and the RGB SRAM trial are synchronized. No release mirror, approval catalog
or hardware was changed/flashed.

## Validation And Hardware Follow-Up

`check_status_snapshots_native.py` executes the production MCU scope/capture,
registry-copy method and all four display exchange headers. It covers concurrent
generations, private descriptors and descriptor identity changes, nested reader
lifetimes, exhausted slots, allocation failure/retry, command invalidation,
nonblocking GUI pull, redraw ordering and session/update mailboxes.

Final host validation: 508 Python tests (507 passed, one skipped) and all
14 native runtime suites passed. No hardware was flashed.

`check_runtime_audit.py` includes that suite alongside the existing OTA, local
bus/UART, LED, JBC USB, display-detail and WLAN regressions. Python source checks
guard generated variants, const reader integration and MCU lock ordering.
Installed SDK syntax checks cover all three MCUs and all four displays. These
are not complete target links or on-device measurements.

Repeat from the project root:

```text
python -m unittest discover -s tools/tests -p test_*.py
python tools/tests/check_runtime_audit.py
python tools/tests/check_wifi_send_native.py --sdk
python tools/tests/check_display_board_syntax.py
python tools/tests/check_display_gui_p4_syntax.py --cache <P4-build-cache>
```

Before release, compile/link the versions above and compare scheduler maxima,
free/largest internal heap, PSRAM, status response times and CPU with MQTT plus
browser/HA active. Exercise scan/remove/readdress, detail navigation, completed
and aborted OTA, and reconnect with 16/32 modules. No percentage performance
gain or hardware soak stability is claimed by the host tests.
