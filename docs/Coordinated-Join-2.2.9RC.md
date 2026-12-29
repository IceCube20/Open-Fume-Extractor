# MCU-Coordinated Join Windows: 2.2.9RC

Included in release 2.2.9RC. The owner confirmed repeated Fan/IO OTA without
new peer timeouts or LEN/SEQ errors on the tested hardware arrangement.
This replaces the boot-announcement policies in the 2.2.7/2.2.8 test notes.

## Behavior

- All eleven node/display sketches have no autonomous physical boot JOIN sender,
  retry timer or boot-attempt state left. This applies to cold boot, OTA, manual
  software restart and unexpected resets.
- The MCU invites unknown nodes about every five seconds when scans/OTA are not
  already occupying discovery. Known physical UIDs are acknowledged before the
  invitation; authenticated WiFi peers are not searched on the physical bus.
- An invitation reserves 64 ms for replies. A quiet branch uses one window, not
  a pair of full 450-ms scans. Once the window ends, normal physical requests can
  run for at least 50 ms before another search window is opened.
- A node replies once per received grant. UID-derived short slots use delays
  of 5-50 ms, with 3 ms between slots. Slots can overlap between nodes: bounded
  UID-prefix splitting and exact-UID acknowledgements resolve those groups.
- New nodes remain eligible until acknowledged. A missed window does not disable
  discovery permanently; subsequent invitation sessions can find them again.
- Physical discovery replies are gated in the shared Link, not just in the app
  timer: no grant, wrong sequence, duplicate or expired grant means no UART TX.
  A subsequent valid MCU frame revokes the previous grant. V2 grants expire
  56 ms after local decoding, leaving an 8-ms margin in the MCU window.
- The MCU also refuses UID announcements processed outside its reserved window.
  Physical UART buffering before decoding is not a synchronized arrival clock;
  these checks are not a guarantee against every possible scheduling/electrical
  fault on real hardware.
- OTA adoption still prioritizes the remembered address with INFO plus validated
  status and the existing bounded recovery accounting. It needs no unsolicited
  JOIN. LED-sync broadcasts still do not establish initial module connectivity.
- Display WiFi HELLO/PROOF/READY and authenticated network operation are separate
  and unchanged. Serial discovery responses stay on the physical request's path.

An idle invitation reserves about 1.28% of bus time at a five-second interval,
plus the small known-UID acknowledgement overhead. Multiple new/colliding nodes
need additional windows; discovery completion is not guaranteed within five
seconds. Normal error counters are not hidden or reset by this feature.

## Wire Extension

The physical OFE framing, CRC, escaping and 250000-baud 8N1 setting are unchanged.
`CMD_DISCOVER_UID` remains `0x26`, with replies `0xA6`.

| Message | Payload | Length |
| --- | --- | --- |
| Existing exact UID ACK | `01 00 session32 uid64` | 14 |
| Existing full-window UID query | `01 01 session32 bits prefix64 round` | 16 |
| New short-window query | `02 01 session32 bits prefix64 round 40` | 17 |
| UID reply | existing status/type/UID/address/version/caps fields | 18 |

Multi-byte fields retain their existing little-endian encoding. `40` is hex for
the fixed 64-ms window, not a configurable delay. Unsupported window sizes are
rejected. Legacy queries retain their existing 5-383-ms slot delay and 420-ms
local response lifetime within the MCU's 450-ms reception window.

The Link normalizes V1 queries to the existing deferred app handler with
`[round]`; V2 uses `[round, 64]`. Only the transmitted response command is changed
to `0xA6`. A physical legacy `DISCOVER` query can grant one `0xA3` response, so
startup/manual scans and old MCU implementations remain usable. Marked legacy
fallback rounds still suppress UIDs already acknowledged in that search session.

The periodic 96-address legacy INFO sweep remains limited to its previous
120-second interval, not each five-second invitation. Startup/manual assignment
continues to use the established full UID/legacy discovery path.

## Migration and Versions

Update the MCU first, then all seven module types and all four displays. New
nodes remain discoverable by an old MCU's startup/manual/periodic full scans,
but its automatic hotplug search does not gain the new short interval. Old
running node firmware may still send unsolicited JOINs until upgraded, so a
mixed installation is not fully coordinated. Settings do not need to be erased.

| Target | Prepared version |
| --- | --- |
| MCU-S3 / MCU-P4 PRE-V3 / MCU-P4 PoE | 2.2.9RC, Developer suffix for normal developer builds |
| Fan/IO | 1.1.93RC |
| Fan/IO Pro | 1.1.88RC |
| JBC FAE Bus | 1.1.82RC |
| JBC USB | 1.1.97RC |
| Weller Zero Smog Bus | 1.1.96RC |
| Universal RS232 | 1.0.91beta |
| Modbus RTU | 1.0.78beta |
| Display QSPI 320x480 | 1.4.66RC |
| Display ST7796 320x480 | 1.0.76RC |
| Display S3 RGB 800x480 | 1.4.96RC |
| Display P4 800x480 | 1.0.57RC |

Suggested hardware checks after migration:

1. Reconnect a powered known node; verify directed adoption without a JOIN burst.
2. Power up a previously unknown node; verify automatic discovery/assignment
   without pressing Scan. Watch multiple invitation windows when nodes share slots.
3. Perform module OTA and compare other nodes' timeout/LEN/CRC/SEQ counter deltas.
4. Repeat with wired and WiFi displays; verify native HA/MQTT updates, LEDs and
   control responsiveness during the short physical receive windows.
5. Verify manual scan/address assignment and a full cold start of the installation.

Historical errors remain historical. Discovery collisions inside reserved windows
can still increment physical parser counters; those counters do not prove a
collision with a normal polling reply. One active MCU per physical bus remains
mandatory. Very late ordinary replies, duplicate addresses and wiring/Auto-DE/RE
faults remain separate risks, not proven fixed by discovery coordination.

## Host Verification

- `tools/tests/join_pacing_native/run.py`: actual deferred handlers and slot-delay
  functions for all eleven sketches, no autonomous transmitters, expiry, OTA
  suppression, normal/short grants and timer wrap.
- `tools/tests/uid_discovery_native/run.py`: actual shared Link, search state,
  reply builders and MCU coordinator on all three profiles; unsolicited/duplicate/
  stale grant rejection, next-MCU-frame revocation, strict window validation,
  legacy compatibility, physical/network separation, exact ACKs and 64-bit prefix
  bounds. A 32-node simulation exercises overlapping short slots and admission.
- Existing registry/recovery, parser, receive-window, physical-send guard and
  mixed wired/WiFi dispatcher regressions remain enabled.

These are host tests, not ESP firmware builds or measurements of an electrical
RS485 installation. Hardware acceptance remains pending.
