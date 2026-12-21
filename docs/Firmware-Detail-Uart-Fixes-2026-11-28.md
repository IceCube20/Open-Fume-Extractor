> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Detail Snapshots And UART TX 2026-11-28

Final implementation step for the two remaining targeted findings from the
[runtime audit](Firmware-Runtime-Audit-2026-11-27.md). This is source/native-test
completion, not ESP target compilation, a release approval or hardware validation.
MCU sources, installed dependencies, private settings and diagnostic snapshots
are unchanged in this step. No firmware was flashed or published.

## Source Versions To Compile

| Canonical sketch under Module | Version |
| --- | --- |
| DisplayModule_320x480 | 1.4.45RC |
| DisplayModule_ST7796_320x480 | 1.0.55RC |
| DisplayModule_800x480 | 1.4.61RC |
| DisplayModule_P4_800x480 | 1.0.24RC |
| UniversalRs232Module | 1.0.82beta |
| ModbusRtuModule | 1.0.69beta |

The previous JBC USB step remains 1.1.88RC, and Fan/IO Pro remains 1.1.78RC.
The MCU 2.1.70 running comparison does not need to be changed for these fixes.

## Display Selected-Detail Ownership

Each display has two persistent detail records in one allocation: a transport
model and a GUI snapshot. This adds one record, approximately 8 KB, using the
existing PSRAM-preferred allocator/fallback policy. Allocation or mutex failure
uses the previously tested boot-error path rather than a stack fallback.

Transport handlers exclusively write their model under a task mutex. GUI service
tries a zero-wait snapshot copy before applying deferred UI changes. It keeps its
previous complete record when transport is busy. Neither rendering nor panel
flush holds the model mutex. A publication revision avoids copying on every UI
tick when no relevant frame has arrived. The mutex/records are allocated once,
not per update.

Selection requests carry an atomic address/generation ticket. Navigation seeds
only the GUI record, not the record currently being parsed by transport. A reply
for another selected address cannot overwrite the GUI record; changing selection
while an older frame is being handled also invalidates its publication. Reopening
the same module requests a new generation. The wire protocol has no request nonce,
so an old reply for the same address after an A-B-A sequence is not distinguished
from a fresh reply; unrelated module identities are not mixed.

Leaving detail view releases the selection constraint so Home background caches
can continue fetching other modules. The same-task transport/UI fallback uses
the same ownership selection, without treating transport parsing as GUI writes.
This corrects the selected-detail finding, not every shared status/summary cache
or every possible UI concurrency issue in the project.

## Nonblocking Universal/Modbus TX

Local sends now copy validated complete frames into fixed owned storage and
return promptly. Service copies at most one frame into the SDK UART TX ring
after checking sufficient space, with room reserved for driver metadata. The
SDK ring is configured to 512 bytes before UART initialization. Only this service
writes the UART, under the module state guard; configuration changes are rejected
while frames are queued/draining. The checked admission prevents waiting for wire
capacity inside the state mutex. The driver feeds the hardware continuously,
including frames longer than a FIFO, instead of inserting loop-sized byte gaps.

Completion is polled using zero-time uart_wait_tx_done. No LOCAL.write/flush wire
wait remains in the two sketches. Universal owns 33 slots: one in-flight frame
plus all 32 possible output OFF commands. Modbus uses one UART slot in addition
to its existing profile/safety queues. Universal's fixed TX storage is about
6.5 KB; Modbus's is about 0.25 KB, plus SDK TX-ring resources. There is no growing
queue or per-send heap allocation.

An OK result means the complete validated frame was accepted into owned local TX
storage. It does not mean it already left the wire, was acknowledged or changed
the physical device. Invalid/full/unhealthy admission is rejected; malformed
lines are never silently truncated. WO state remains an accepted command target;
RW values retain confirmed readback. Rejected Universal commands restore their
previous value/text/timing/readback state.

Automated polls/repeats do not flood a busy outbox. Universal response deadlines
are still checked while other sends are queued. Modbus response timing is refreshed
when its actual transmit drains; raw traffic cannot interleave with an outstanding
Modbus profile exchange. Driver errors or a bounded transmit/drain stall mark TX
unhealthy and block further submissions, which also makes the local link unavailable.
Recovery requires UART restart/reboot; pending Modbus safety debt deliberately
blocks profile changes rather than discarding the owed OFF.

Universal failsafe drops unsent normal commands without cutting a frame already
handed to hardware, then has space for every configured OFF. Modbus retains each
OFF debt until hardware drain, including on submission/driver failure and abort.
OTA preflight pumps TX within a two-second budget and cannot start
flash with outstanding bytes or an unhealthy UART. Excessive slow traffic can
therefore cause a real BUSY result; retry after it drains. This bounded maintenance
preflight still waits in the command path. It is not a claim that OTA, NVS or every
SDK entry point is universally nonblocking.

## Local Validation

- `check_display_detail_exchange_native.py`: all four actual helpers/navigation
  prefixes; allocation failure, selection switches during receive, stale identity,
  Home fetch release, nonblocking GUI copies, fallback and concurrent 8-KB snapshots.
- `check_local_uart_tx_native.py`: actual queue and Universal command/failsafe
  functions; bounds/order/copies, ring backpressure, final hardware drain, error,
  timeout/wrap, rejection rollback, RW state and all 32 safety OFFs.
- `check_module_ota_native.py`: all seven OTA implementations; Modbus uses the
  real TX queue/send/service helpers with simulated hardware drain. Wire-before-
  flash order and retained OFF debt on driver failure are checked.
- Existing display allocation/editor/OTA, fault decoding, command mailbox,
  local-bus, Modbus transaction and command-target regressions are retained.
- P4 display generation and RGB SRAM trial are synchronized; no MCU crash
  diagnostic snapshots were regenerated.

Result: the listed new native suites and the existing display reliability,
fault, mailbox, module OTA, local-bus, Modbus transaction and command-target
regressions passed. Python discovery passed 469 tests, with one skipped.

Native tests use controlled SDK/device substitutes. Remaining acceptance work is
target compilation, physical station/device communication, rapid display navigation
while receiving, low-baud/long-frame sends, UART fault/recovery, interrupted OTA,
and long-running stack/heap/CPU measurements. The targeted source audit list is
implemented across the linked steps; this does not prove all firmware bug-free.
