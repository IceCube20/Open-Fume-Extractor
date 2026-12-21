> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Display Dispatcher Stack Fix 2026-11-28

## Evidence

The RGB S3 startup crash names `rs485_bus` (8192-byte stack). Its exact ELF was
matched by SHA-256:
`67b5253289c8953b6f0feee5cfb66e7ec1e72205d1547126ac104530683f2db2`.
It was built with Arduino-ESP32 3.2.0 / IDF 5.4.1.

The first usable trace decodes to:

1. SHA-256 / HMAC finish.
2. `OfeDisplayWifi::send`, `sendHook`, `Link::send`.
3. `send_info`, inlined into `handle_frame`, sending the INFO response.
4. `rs485_task` (including the polling loop).

`handle_frame` has a 0x1b00 / 6912-byte frame, confirmed both by its Xtensa ENTRY
instruction and the trace's stack-pointer difference. ELF debug scopes show many
inlined `send_status_response` packet locals (197 bytes each), repeated settings
response packets and the inlined WiFi configuration view (768 bytes). These are
reserved by the dispatcher even when a different command such as INFO is handled.
Nested authenticated sending then exhausts the remaining task stack. This is not
evidence of a failed PSRAM allocation or a GUI mailbox critical-section failure.

## Change

All four display variants explicitly keep general ACK and settings ACK functions
out of line. WiFi configuration handling also has a no-inline boundary. Response
buffers remain local to the functions, not global shared scratch. The existing
detail model guard and GUI snapshot exchange are unchanged. No new allocation,
queue, task, stack enlargement, protocol or display-timing change is introduced.
The added function calls have not been benchmarked on target.

The explicit ACK prototypes are placed immediately after the protocol namespace
import, before the value-stream handler include. Arduino suppresses its generated
prototype when an explicit declaration exists; a declaration next to the later
function definition left the earlier included handlers without a visible symbol.
Source tests also enforce this declaration/include order in all four variants.

Source versions: QSPI 1.4.46RC, ST7796 1.0.56RC, RGB S3 1.4.62RC, P4 1.0.25RC.
MCU and other module sources are not changed for this correction. P4 and RGB SRAM
trial derivatives are regenerated with their existing checked generators.

## Verification And Remaining Work

Source tests guard the three no-inline boundaries in every display. Native tests
exercise the actual ACK, settings and event response functions and the existing
concurrent event mailbox. ACK/mailbox, detail-exchange and display reliability
native suites passed for all four displays. The full Python suite passed 471
tests with one skipped. Both generated display derivatives passed their checks.

No ESP firmware is built or flashed in this step. The reduced target frame size
must still be measured in the newly compiled ELF; source/native tests alone do
not establish the target's complete worst-case stack budget. Recompile the used
display variants, test wired/WiFi discovery, status/detail navigation and OTA,
and check task stack headroom during a long-running test. Keep the matching ELF
if any new panic occurs.
