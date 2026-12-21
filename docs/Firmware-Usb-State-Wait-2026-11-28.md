> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# JBC USB State Wait Correction 2026-11-28

Canonical source version: **JbcUsbModule 1.1.88RC**.
MCU sources, other modules, installed dependencies and diagnostic snapshots are
unchanged in this step. No ESP builds, flashing or publication were performed.

## Ownership And Bus Availability

The JBC USB worker's recursive state mutex can now be paused around an already
submitted, owned USB completion wait. The helper records and releases the full
recursive lock depth, then reacquires the same depth before the caller reads
the completion status or changes protocol state. An IO-owner marker remains
published under the state mutex while it is released. The existing eight-ms
discovery delay uses the same bounded ownership handoff.

The OFE worker can answer Ping, INFO/CAPS, FAST_POLL, state, telemetry, trace
reads and firmware status during the wait. Discovery and broadcast LED sync
remain available. Configuration, label, trace-control and address mutations
are rejected with BUSY during the paused IO window; broadcast readdressing is
ignored until that window ends. This prevents invalidating the protocol context
that the waiting function will resume. Reads that acknowledge event/trace data
retain their existing semantics.

OTA is intentionally not rejected merely because a USB transfer is pending.
Firmware staging/session state is independent of the USB transfer's buffers.
An existing USB transfer retains its original completion/timeout/free barrier.
Once OTA begins, new USB control/bulk submissions are rejected and the main
loop does not run USB transport/protocol work until the OTA session is released.
The timeout/abort/retry behavior from the earlier OTA ownership fix is preserved.
This avoids introducing a random BUSY failure at normal first-BEGIN.

The main loop also avoids entering protocol work while a different task owns
an IO pause. A failed dedicated-task startup retains the previous single-loop
fallback: without a separate OFE worker, it cannot provide simultaneous bus
service while the one loop is waiting.

## Validation

`python tools/tests/check_usb_state_wait_native.py` compiles the real JBC
`OfeRs485Task.h` and extracted production bus dispatcher with SDK substitutes.
It checks recursive depth restoration, concurrent OFE access during the pause,
configuration/address gates, unchanged OTA dispatch, and failed startup/fallback.
Source guards also check that each protocol-loop phase stops during OTA.

`python tools/tests/check_jbc_usb_native.py` runs 30 transport/lifetime cases,
including OTA already active and OTA beginning during Control/Bulk completion.
No subsequent transfer is allocated/submitted until OTA stops, while the owned
transfer can finish and be freed normally. Earlier late-callback, cancellation,
failed-free, disconnect and partial-startup cases still pass.

The seven-module OTA native regression suite also passes. Python discovery
completed successfully: 469 tests, one skipped. These are native host
tests, not ESP compilation or real USB/SMP/flash timing validation. Hardware
checks should include station discovery/reconnect, live bus telemetry during a
missing USB response, service/config writes, and interrupted OTA.

## Remaining Scope

The later [detail/UART follow-up](Firmware-Detail-Uart-Fixes-2026-11-28.md)
implements the two targeted areas listed below. The list records the scope
boundary at the time of this USB-only step.

- Universal/Modbus UART writes/flushes under the shared state lock still need
  owned transmit/configuration/cancellation handling. The USB helper is not
  automatically enabled for them: raw requests originate in the OFE task, and
  Modbus safety-OFF/profile response timing must remain intact.
- Display selected-module detail publication still needs a consistent snapshot
  design. The already-corrected atomic command mailbox is a different path.
- SDK allocation/driver entry points, normal LED rendering, and non-USB module
  operations were not all converted into nonblocking IO by this change.

In particular, this is not a claim that every shared-lock or firmware-stability
finding has been resolved. Keep the running MCU 2.1.70 comparison unchanged.
