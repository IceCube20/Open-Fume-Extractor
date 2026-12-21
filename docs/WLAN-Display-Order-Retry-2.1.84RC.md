> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# WLAN display ordering and reply retry, 2.1.84RC

## Scope

This changes MCU and display application code, not the SDK, Ethernet buffer
counts, task priorities, refresh rates or timeout budget. Packet layout, HMAC,
pairing keys, peer-address checks and session nonces remain unchanged. Mixed
old/new firmware remains wire-compatible; both sides need updating for the
complete correction.

| Application | Version |
| --- | --- |
| MCU-S3 / MCU-P4 / MCU-P4-PoE | 2.1.84RC (local Developer suffix as configured) |
| QSPI 320x480 | 1.4.49RC |
| RGB S3 800x480 | 1.4.65RC |
| P4 800x480 | 1.0.28RC |
| ST7796 320x480 | 1.0.59RC |

## Heartbeats Overtaking Data

Previously, every accepted heartbeat advanced the one receive watermark. A
valid, unseen data packet arriving behind that heartbeat was then discarded.
The failure was reproduced in both directions using the actual send/receive
handlers and authenticated packets.

The receive path now separately remembers the last accepted data counter.
Normal telemetry and the five display live/cache commands may arrive behind
at most four newer heartbeat counters, within 1,200 ms of the newest accepted
heartbeat. This is not a general unordered-command window:

- HMAC, current peer/session and frame/address validation run first.
- A data frame must be newer than every previously accepted data frame.
- The highest accepted counter must belong to a heartbeat, not newer data.
- Configuration, power-save, events, writes and OTA retain strict ordering.
- Duplicate data packets, old heartbeats and stale sessions remain rejected.
- The overall receive watermark never moves backwards.
- Pairing, cable handover and readdress/session reset clear the ordering state.

The extra counter state is 12 bytes per peer, without heap allocation. It does
not recover packets overtaken by newer data, packets outside the bounded
window, or actual packet loss. Real response timeouts remain visible.

## Failed Display Replies

Previously, the display send hook consumed a response even if UDP enqueue
failed, without retaining it for another attempt. The MCU could only expire
that unanswered transaction. A timed reply also discarded its measurement
token before knowing whether enqueue succeeded.

Each display now has one fixed reply slot. A failed authenticated unicast
response is retained byte-for-byte, including any user-event payload, and
gets at most three additional sends with a minimum 4-ms interval. The slot
expires after 100 ms. Retry uses a fresh authenticated transport counter but
the original OFE sequence and payload; it never re-executes the request
handler or repeats a user action to construct a new response.

Retries run cooperatively from the transport poll, after configuration,
endpoint, WiFi and session checks. New network requests wait briefly while
the reply is pending, so they cannot overwrite its context. UART polling
remains active. Success, retry exhaustion, expiry, disconnect or session
reset releases the slot. There is no blocking retry loop or dynamic queue.

Timing tokens survive enqueue failure and are consumed only after a successful
send. Display processing time includes the retry wait. This retains meaningful
timing diagnostics and does not add handshake/probe packets to healthy traffic.
An existing handler that immediately reboots can still restart before a queued
retry runs; this is not an OTA protocol or reboot-flow redesign.

## Validation

- `python tools/tests/check_wifi_order_native.py`: actual handlers from all four
  display variants and all three MCUs; both overtake directions, duplicate and
  stale data, write/OTA rejection, authenticated session/frame rejection,
  boundary conditions, wrap, payload retention, timing tokens, bounded retry,
  persistent failure, expiry, disconnect and session reset.
- `python tools/tests/check_wifi_send_native.py`: previous MCU enqueue-failure
  correction and legacy/timed/OTA/broadcast transport regressions.
- `python tools/tests/check_wifi_send_native.py --sdk`: changed MCU units and
  sketches checked with the installed S3/P4 compilers.
- `python tools/tests/check_display_board_syntax.py`: all three S3 display
  sketches checked with their installed board/SDK flags.
- `python tools/tests/check_display_gui_p4_syntax.py --cache <P4-build-cache>`:
  generated P4 sketch checked with the real cached compiler configuration.
- `python -m unittest discover -s tools/tests -p test_*.py`: repository regression
  and integration guards.

No device is flashed by these tests. A full application build/link and the
on-device WiFi/RS485, touch/event, handover and OTA tests remain necessary.
The previous production snapshot had very rare remaining timeouts; these
reproductions establish concrete firmware weaknesses, not proof that they
caused every observed timeout.

## Kurzfassung

Gueltige Live-Antworten gehen nicht mehr allein durch ein ueberholendes
Lebenszeichen verloren. Doppelte/veraltete Daten und Schreib-/Updatebefehle
bleiben abgesichert. Fehlgeschlagene Display-Antworten erhalten bis zu drei
kurze, nicht blockierende Wiederholungen mit unveraendertem Inhalt. Fuer den
vollstaendigen Gegentest MCU und die verwendeten Displays neu kompilieren
und aktualisieren; andere Busmodule brauchen diesen Fix nicht.
