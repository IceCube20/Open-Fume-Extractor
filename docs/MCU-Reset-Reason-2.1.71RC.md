> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# MCU Reset Cause - 2.1.71RC

The owner reported another sporadic PoE MCU reboot without capturing its serial
log. Its cause is **not established**. A panic, watchdog, power interruption,
software restart and an external reset must not be conflated. The previous
MQTT scratch-buffer correction remains in place; this report alone neither proves
nor disproves another MQTT fault.

## Lightweight Follow-up

All three MCU profiles now expose the ESP-IDF reset reason for the current boot:

- Startup prints `[BOOT] reset=NAME (number)` before networking starts.
- The existing authenticated state JSON gains `reset_reason` (number) and
  `reset_reason_name` (stable token), also included when that JSON is exported.
- Status / MCU System shows **Last reset / Letzter Reset** in developer mode.
  The code remains visible for unknown future causes; older firmware responses
  without these fields display a dash.

Classification follows the pinned [ESP-IDF 5.5.5 public enum and API](https://github.com/espressif/esp-idf/blob/v5.5.5/components/esp_system/include/esp_system.h).
Panic does not specifically mean stack overflow. Software restart does not prove
a user requested it. Brownout/power-glitch indicates the reset class, not the
electrical root cause. No automatic restart or recovery behavior changes.

There is no NVS/SD/USB crash logging, panic handler, new task, heap buffer,
periodic sampler or task priority/stack change. The existing JSON buffer handles
the short extra fields. This is not a persistent reboot history or a backtrace.
An intervening reboot, power cycle or flash changes which reset is reported.
Installing this version cannot recover a previously lost crash log.

## Next Observation

Compile the normal **PoE** sketch with the board's existing matching settings;
no flash/partition erase is required. After a spontaneous reboot, capture the
Status reset cause or state export **before** manually restarting again. Keep the
exact ELF/BIN and full serial panic log if possible; these are still needed to
identify a failing task/function. Do not label this diagnostic addition a crash fix.

The optional existing crash-diagnostic build still provides task reserves and
heap/context samples. It remains disabled in normal builds and is not enabled
automatically by this change. Existing versioned diagnostic snapshots are not
overwritten.

## Verification

Native tests exercise the actual helper in all three generated source profiles,
all 16 SDK causes, unknown fallback and repeated JSON reads. UI tests exercise
both languages and missing/old API fields. Source checks cover setup/include/API
integration, and existing MQTT formatter/task-allocation regressions are retained.
ESP target compilation and hardware follow-up remain separate acceptance steps.

Validation on 2026-11-29: all three native reset-helper profiles passed (4800
JSON reads total), both-language JS formatting checks passed, existing MQTT
stack/wire regressions passed in both capacity profiles and all three allocation
modes, and the Python suite passed 472 tests with one skipped. Playwright passed
128 actual MCU-System layouts with the longer reset label, DE/EN, WiFi/Ethernet,
developer/community modes and repeated 320-to-2560-pixel resizing. Mobile and
desktop screenshots were inspected. Both generated MCU profiles are synchronized.
No ESP firmware was compiled, flashed or published.

## Follow-up PoE Snapshot

The supplied 2026-11-29 10:36 status snapshot reports `PANIC (4)` and 6h 25m
uptime. It confirms the class of the latest reset, not its failing task or a
specific stack overflow. Current free heap is 302 KB, minimum 215 KB and the
recorded minimum largest block 172 KB; these values do not indicate current
heap exhaustion and do not exclude earlier corruption. The 59.73-ms logic peak
includes waiting/preemption and is not a panic backtrace.

A cached PoE 2.1.71RC-Developer ELF was inspected read-only:
SHA-256 `992464b7575c0424d073e7d64496369183f60a66eab71f407a2e55b8bc1c46fb`.
Its `mqtt_publish_state` entry reserves 544 bytes instead of the earlier
3136-byte frame, confirming the previous scratch-storage reduction in that
build. `mqtt_service_task` reserves 128 bytes, `mqtt_main_input_options_extra`
1392 bytes and `build_state_json` 1200 bytes. These are individual entry-frame
sizes, not complete worst-case call chains. The snapshot has no crash ELF hash,
so this cache is not asserted to be the exact binary that panicked.

Prepared and checked an isolated local-only PoE sketch at
`tools/tests/build-checks/crash-2.1.71-poe/OpenFumeExtractorMCU_P4_POE/`.
It enables the existing task-health diagnostic mode and keeps HTTPS off.
Normal source/task settings and previous diagnostic snapshots are unchanged.
The diagnostic copy may contain private configuration and must not be published.
It was **not** compiled or flashed. Capture serial from boot through the next
panic, including `[STACK WARN]`, `[STACK CRIT]`, heap/context samples and the
panic's ELF hash; retain the newly compiled diagnostic ELF/BIN.
