> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Module Edge Corrections 2026-11-28

Follow-up to the [runtime audit](Firmware-Runtime-Audit-2026-11-27.md) and
[first reliability corrections](Firmware-Reliability-Fixes-2026-11-27.md).
Scope is deliberately limited to three findings. MCU sources, display sources,
private configuration, installed libraries and diagnostic snapshots are unchanged.
No ESP target compilation, flashing or publication was performed.

## Changes And Source Versions

| Module | Version | Correction |
| --- | --- | --- |
| Universal RS232 | 1.0.81beta | Both binary hex parsers reject incomplete bytes/prefixes before reading the second character. |
| Modbus RTU | 1.0.68beta | Raw and CRC-appended commands propagate send failure instead of reporting OK. |
| Fan/IO Pro | 1.1.78RC | Release I2C before new GPIO owners claim its old pins, then initialize on the new pins. |

Universal retains valid separator, wildcard and value-template syntax. Parsing
does not add allocations or a second pass over the input.

Modbus CRC-appended raw commands accept at most 94 payload bytes in the existing
96-byte frame buffer. Empty or oversized input is rejected without transmission
or silent truncation. Zero/short UART writes fail the command; tracing records
only bytes actually accepted, and only complete sends increment the TX counter.
Generated profile requests do not acquire pending-response ownership after a
failed write; they enter the existing recovery interval instead. Successful raw
send status still means local UART transmission, not a remote device ACK.
This change does not remove the existing blocking UART flush.

Fan/IO Pro checks I2C teardown before touching the new GPIO configuration. It
also checks Wire.begin before sending sensor initialization commands. Missing
sensor ACK leaves the sensor unavailable, as before; it does not invalidate an
otherwise usable GPIO map. Disabling/changing the sensor releases the old bus,
including a bus that initialized successfully but had no responding sensor.

## Validation

`python tools/tests/check_module_edge_native.py` extracts the actual changed
functions and runs them with native SDK substitutes. Coverage includes:

- Truncated hex bytes and prefixes at the last readable byte before a protected
  memory page; valid bytes, wildcards, templates and output-buffer limits.
- Modbus payload-size boundaries, CRC space, failed/partial UART writes,
  command responses and pending-request ownership/recovery.
- Actual Fan/IO Pro hardware reconfiguration: pin changes, sensor disable and
  re-enable, begin/ACK/end failures and restoration to the old pin mapping.
- Existing native Modbus transaction/echo/exception/timeout/queue regressions.

The seven-module OTA native suite and local-bus diagnostics suite are also run
to check compatibility with the previous safety corrections. Target compilation
and physical UART/I2C tests remain the owner's next step.

Result: the new native suite, existing Modbus transaction regression, seven-module
OTA suite and local-bus diagnostics suite passed. Python discovery also passed:
469 tests, one skipped. The compile steps in these suites are native host tests,
not ESP firmware builds.

## Remaining Audit Work

Display command/detail synchronization, blocking UART and JBC USB waits under
shared locks, the installed NeoPixel initialization failure path and ongoing
stack/heap high-water measurements remain open. These three narrow fixes do
not claim to resolve those separate items or prove long-term hardware stability.

Subsequent work on the same date fixes the command mailbox and the installed
NeoPixel failure path; see [Display Handoff And NeoPixel](Firmware-Display-Handoff-2026-11-28.md).
Detail-data synchronization and blocking IO remain open.
