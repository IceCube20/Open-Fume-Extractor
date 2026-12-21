> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# WLAN display send handling, 2.1.83RC

## Evidence

The supplied 55.643-second trace for display 0x41 contains 1,100 events:
562 TX, 536 RX, one timeout and one stop marker. Of the TX events, 26 are
physical cable-detection PING probes. A DISPLAY_MODULE_DETAIL request at MCU
uptime 85,578,706 ms, sequence 37 (0x25), has no matching response in the trace.
It expires exactly 1,000 ms later. A different request with the same sequence
27.677 seconds earlier succeeded; it must not be paired with this timeout.

The accompanying diagnostic snapshot reports 6,556 / 6,556 successful timing
samples for this display, with maximum RTT 449.46 ms and average display
processing 0.53 ms. Timing samples count only successfully enqueued sampled
UDP datagrams. They do not prove that every attempted send succeeded. The
trace itself does not contain socket error codes or wire-level captures, so
the exact cause of the missing response remains unproven.

## Correction

Previously, Link::send() fell back to the physical UART when the network send
hook returned false. startAsyncDisplayRequest() nevertheless armed a WLAN
response slot and counted a request. This could create a one-second timeout
for a datagram which the network socket had never accepted.

Async display requests now use Link::trySendNetwork(). On failure, no UART
frame is sent and no response slot, TX trace event or response-timeout budget
is started. The existing cooperative scheduler can attempt the current data
again on its next eligible slot. There is no blocking retry, additional
request queue, deadline extension or change to packet authentication/replay
protection. Existing physical probes and general requests retain their
previous transport behavior. Truly unanswered accepted requests still time
out normally.

Developer diagnostics now expose WLAN send failures separately, including
errno, packet kind, OFE command, sequence and age of the last failure. These
counters survive resets of the optional timing measurement and cost a fixed
256 bytes for all 16 display addresses; no heap allocation is added. They
cover the normal authenticated control channel, not the separate OTA bulk
protocol. An errno of zero means no socket error code was supplied, for
example an encoding/authentication failure before sendto().

## Validation and Target Test

- `python tools/tests/check_wifi_send_native.py`: actual Link and async MCU
  scheduler, 600 injected enqueue failures per MCU variant, no UART leakage
  or pending reply slot, later recovery, payload integrity, sequence wrap,
  offline/lock/OTA guards, and real MCU/display timing handlers.
- `python tools/tests/check_wifi_send_native.py --sdk`: changed translation
  units and web-enabled sketches against the installed S3/P4 SDKs.
- `python -m unittest discover -s tools/tests -p test_*.py`: source and UI
  regressions, including German/English send-failure presentation.

Only the MCU requires an updated application for this change. Display wire
formats and display application behavior remain unchanged. After installing
2.1.83RC, compare the separate send-failure counter with new timeout events.
If accepted packets still time out while send failures remain zero, investigate
loss/reordering or the display reply path rather than concluding the problem
has been resolved. No device has been flashed as part of this source change.

## Kurzfassung

Nicht eingereihte WLAN-Anfragen fallen nicht mehr auf RS485 zurueck und
belegen keinen Antwort-Slot. Sendefehler sind in der Entwicklerdiagnose
separat sichtbar; echte Antwort-Timeouts bleiben unveraendert. Der vorliegende
Trace belegt eine fehlende Antwort, aber noch nicht deren Ursache. Fuer den
Gegentest muss nur die MCU neu kompiliert und aktualisiert werden.
