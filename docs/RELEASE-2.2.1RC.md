> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Open Fume Extractor 2.2.1RC

Stable GitHub release for the complete, scrollable display alarm list and the
matching screensaver totals. Community MCU images exclude Developer mode and
private configuration. This release does not change any partition layout.

## Firmware

| Target | Version |
| --- | --- |
| MCU-S3 / MCU-P4 PRE-V3 / MCU-P4 PoE V3.1+ | 2.2.1RC |
| QSPI 320x480 display | 1.4.61RC |
| ST7796 320x480 display | 1.0.71RC |
| S3 RGB 800x480 display | 1.4.91RC |
| P4 RGB 800x480 display | 1.0.51RC |
| JBC FAE Bus | 1.1.77RC |
| JBC USB | 1.1.93RC |
| Fan/IO | 1.1.87RC |
| Fan/IO Pro | 1.1.83RC |
| Weller Zero Smog | 1.1.91RC |
| Universal RS232 | 1.0.87beta |
| Modbus RTU | 1.0.74beta |

The seven interface-module images and bundled Home Assistant integration
0.1.34rc1 are unchanged. Universal/Modbus retain their beta suffixes; this GitHub
release is stable. See [downloads and checksums](FIRMWARE.md).

## Deutsch

- Alle vier Displayvarianten zeigen jetzt die komplette aktive MCU-Alarmliste
  einzeln und vertikal durchscrollbar statt nur sechs beschriebener Eintraege.
  Fuer die vollstaendige Liste MCU und Display aktualisieren.
- Die MCU uebertraegt kleine Alarmseiten mit maximal 85 Byte Nutzlast und einem
  gemeinsamen Snapshot-Kennzeichen. Der Seitenzaehler geht erst nach Bestaetigung
  weiter; ein Sitzungswechsel startet bei Seite null. RS485 und WLAN werden
  unterstuetzt, ohne die bestehende Hintergrund-Taktung aufzuheben.
- Die Displays verwenden einen festen Cache und nur acht wiederverwendbare
  LVGL-Zeilen. Doppelte, umsortierte und unvollstaendige Seiten vermischen keine
  verschiedenen Alarmlisten. Beim Wegfallen von Alarmen wird die Scrollposition
  begrenzt und ueberzaehlige Zeilen werden ausgeblendet.
- Der Bildschirmschoner nutzt jetzt die MCU-Gesamtzahl fuer Alarmzahl und
  "+... weitere". Kritische Alarme hinter Eintrag sechs bleiben rot erkennbar.
  Der Besitzer hat passende Zahlen bei mehr als sechs Alarmen und beim
  Verschwinden von Meldungen auf Hardware bestaetigt.
- Warnungen bleiben gelb, Fehler rot. Die lokale Meldung bei verlorener
  MCU-Verbindung bleibt erhalten. Aeltere Displays koennen den bisherigen
  Sechser-Praefix lesen; aeltere MCUs liefern weiterhin nur diese sechs Details.

## English

- All four display variants show every active MCU alarm in a vertically scrollable
  list. Update both the MCU and the display; older MCUs cannot supply the extra
  details even to a newer display.
- Alarm pages keep the existing six-record v1 prefix and add a versioned tail.
  Packets stay within 85 payload bytes. The per-display cursor advances on ACK,
  sessions restart at page zero, and existing asynchronous WiFi pacing is retained.
- A fixed cache and eight reusable LVGL rows bound memory use. Received-page
  tracking separates snapshots across retries and reordering; shrinking lists
  clamp scrolling and hide obsolete rows.
- Screensaver totals and the "+... more" suffix now use the full MCU count,
  including while alarm details are loading. Critical alarms beyond the first
  six set the error indication as well. The owner confirmed agreement between
  screensaver and list on hardware, above six alarms and after alarms disappeared.

## Validation and Installation

Host regressions exercise the production sender, all four receivers and virtual
list renderers at both MCU capacities, the 100-record cache boundary, ACK cursors,
changed snapshots, missing/duplicate/reordered/malformed pages, old-peer prefixes,
empty/shrinking lists, warning/error colors, languages and MCU loss. Targeted
screensaver assertions cover full counts, remaining-count text, invalid/empty
states and a critical alarm outside the legacy six. Installed SDK/LVGL syntax
checks passed for all four displays and all three MCU profiles. These host
checks do not replace long-term qualification of every hardware combination.

See the [implementation and test guide](Display-Alarm-List-2.2.1RC.md).

Use the signed normal `.bin` for routine OTA; use `*-merged.bin` only for full
USB/web-flasher installation at address `0x0`. P4 PRE-V3 revision limits remain
1-199; P4 PoE limits remain 301-399. HTTPS remains disabled by default.

**MCU-S3 migration remains important:** if the old pre-5-MiB partition table is
still installed, back up configuration and local files and perform the one-time
full-erase USB migration described in the [migration guide](MCU-S3-5MiB-OTA-2.1.98RC.md).
App OTA does not change the table. Devices with the new layout already installed
do not need to repeat it; version alone does not prove which table is installed.
