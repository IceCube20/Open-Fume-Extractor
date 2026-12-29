# Open Fume Extractor 2.2.9RC

Stable GitHub release with coordinated RS485 admission, targeted module OTA
recovery and adaptive SRAM tiles for the S3 RGB display. Community MCU packages
contain no Developer mode or private configuration. HTTPS remains off by default.

## Firmware

| Target | Version |
| --- | --- |
| MCU-S3 / MCU-P4 PRE-V3 / MCU-P4 PoE V3.1+ | 2.2.9RC |
| JBC FAE Bus | 1.1.82RC |
| JBC USB | 1.1.97RC |
| Fan/IO | 1.1.93RC |
| Fan/IO Pro | 1.1.88RC |
| Weller Zero Smog | 1.1.96RC |
| Universal RS232 | 1.0.91beta |
| Modbus RTU | 1.0.78beta |
| QSPI 320x480 display | 1.4.66RC |
| ST7796 320x480 display | 1.0.76RC |
| S3 RGB 800x480 display | 1.4.97RC |
| P4 RGB 800x480 display | 1.0.57RC |

Universal/Modbus retain their beta suffixes; this GitHub release is not a
prerelease. The native HA integration remains 0.1.34rc1.

## Deutsch

- Alle sieben Busmodule und vier Displays antworten auf physischem RS485 nur
  innerhalb der von der MCU freigegebenen Anmeldefenster. Automatische Erkennung
  und manuelle Suche bleiben erhalten; spontane Startmeldungen entfallen.
- Nach Modul-OTA nimmt die MCU den aktualisierten Teilnehmer gezielt wieder auf.
  Normale Timeout-Zählung beginnt nach Geräteinfo und erfolgreicher Statusantwort
  mit einer kurzen Startfrist wieder; eine begrenzte Maximalfrist verhindert,
  dass eine fehlgeschlagene Wiederaufnahme dauerhaft unsichtbar bleibt.
  Fehler anderer Teilnehmer werden nicht pauschal ausgeblendet oder gelöscht.
- Das S3-RGB-Display kann im Hybridmodus 8 kleinere SRAM-Kacheln verwenden, wenn
  die angeforderte Größe nicht sicher verfügbar ist. `render` zeigt angeforderte
  und tatsächlich verwendete Zeilenzahl getrennt. Speicherreserven und der
  sichere Rückfall bei echtem Speichermangel bleiben erhalten.
- Zuerst MCU, danach alle Module/Displays aktualisieren: alte Node-Firmware
  kann weiterhin unaufgefordert senden. Baudrate und Pinbelegung bleiben gleich.

## English

- All seven bus modules and four displays send physical RS485 admission replies
  only in MCU-granted windows. Automatic detection and manual scanning remain;
  unsolicited boot announcements are removed.
- After module OTA, the MCU prioritizes recovery of that node. Ordinary timeout
  accounting resumes after device information and a valid status reply, with a
  short settling interval and a bounded maximum recovery interval. Failures on
  other nodes are not globally hidden and their history is not cleared.
- S3 RGB hybrid mode 8 can use a smaller SRAM tile when the requested size is
  unavailable within the existing safety reserves. `render` reports requested
  and actual tile lines separately. Real allocation failures retain safe fallback.
- Update the MCU first, then all modules/displays: older node firmware can still
  transmit unsolicited announcements. Baud rate and pin assignments are unchanged.

## Validation And Installation

The owner repeated Fan/IO OTA on hardware without new peer timeouts or LEN/SEQ
errors, and confirmed S3 mode 8 survives restart with a requested 40-line tile
using 36 actual lines. Host regressions cover admission grants, UID discovery,
OTA recovery and bounded SRAM fallback. These checks do not prove every electrical
bus arrangement collision-free; discovery replies can still collide inside a
reserved window and are resolved by UID-prefix search.

Use signed normal `.bin` files for OTA; use `-merged.bin` only for full USB
installation at `0x0`. P4 PRE-V3 revision limits remain 1-199, PoE 301-399.
MCU-S3 devices still using the old partition table require the previously
documented one-time backup, full erase and USB migration to 5-MiB OTA slots.
Already migrated devices do not need another erase. No devices are flashed
as part of release preparation.

Details: [coordinated admission](Coordinated-Join-2.2.9RC.md),
[S3 tile allocation](S3-Hybrid-Tile-1.4.97RC.md),
[Deutsch](de/bus.md) / [English](en/bus.md).
