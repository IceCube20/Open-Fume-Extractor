> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Open Fume Extractor 2.1.91RC

Stable GitHub release with community MCU firmware, configurable Fan/IO minimum
RPM and updated display firmware. Community MCU images exclude private/local
configuration and developer functionality. Developer builds remain local.

## Firmware

| Target | Version |
| --- | --- |
| MCU-S3 / MCU-P4 PRE-V3 / MCU-P4 PoE V3.1+ | 2.1.91RC |
| JBC FAE Bus | 1.1.76RC |
| JBC USB | 1.1.92RC |
| Fan/IO | 1.1.86RC |
| Fan/IO Pro | 1.1.82RC |
| Weller Zero Smog | 1.1.90RC |
| Universal RS232 | 1.0.86beta |
| Modbus RTU | 1.0.73beta |
| S3 RGB 800x480 display | 1.4.88RC |
| P4 RGB 800x480 display | 1.0.48RC |
| QSPI 320x480 display | 1.4.58RC |
| ST7796 320x480 display | 1.0.68RC |

All module exports are refreshed to their current source versions. Universal
and Modbus retain their existing beta suffix; the GitHub release is stable.
The [firmware downloads/checksums](FIRMWARE.md) list the complete set.

## Deutsch

- Fan/IO und Fan/IO Pro: Mindestdrehzahl in RPM im GPIO-Hardware-Editor
  einstellbar. 0 deaktiviert die Zusatzpruefung; die Meldung fuer fehlendes
  Drehzahlsignal bleibt separat. Der Grenzwert wird im Modul gespeichert und
  in Hardwaredateien exportiert/importiert. Alte Einstellungen werden migriert.
- Displays: Ausrichtung 0/180 Grad ohne normalen Neustart, ueber Display-Menue,
  MCU, MQTT und die aktuelle native HA-Integration steuerbar. PERF-Autoausgabe
  ist standardmaessig ausgeschaltet und ueber die CLI schaltbar.
- WLAN-Symbol in der urspruenglichen Form mit Empfangsstufen und sichtbaren
  grauen inaktiven Boegen im hellen und dunklen Modus.
- Homescreen: Der gewaehlte Hauptausgang folgt direkt auf die JBC-Kachel;
  danach erscheinen die weiteren unterstuetzten Modul-Kacheln.
- Eigene Display-Updates werden auch bei offener Verbindungseinrichtung
  sichtbar. Die Updateanzeige nennt den tatsaechlichen Weg WLAN oder RS485.
- P4 RGB: Kein automatischer Boot-DMA-Resync mehr, der im Hardwaretest den
  Bildversatz ausgeloest hatte. Der bestaetigte Renderpfad bleibt erhalten.
- S3/P4 RGB: LVGL 9.6.1 zusaetzlich zu 9.6.0 freigegeben, mit angepassten
  Bitmap-Grenzen im Font-Cache. Andere Versionen bleiben bis zur Pruefung gesperrt.
- Aktuelle Modul-Builds enthalten die vorbereiteten Laufzeit-, Parser- und
  Bus-Schutzkorrekturen sowie die taskuebergreifenden Status-Snapshots.

## English

- Configurable minimum RPM for Fan/IO and Fan/IO Pro, including persistent
  hardware configuration, schema-3 backup files and legacy migration.
  Zero disables only the low-speed fault, not missing tach feedback.
- Live 0/180-degree orientation and configurable PERF serial logging for displays.
- Original WiFi glyph with reception levels and theme-aware inactive arcs.
- Selected main-output card is kept near the top of the Home module cards.
- Local update pages close connection overlays and show the actual OTA transport.
- P4 native boot no longer forces the DMA resync linked to image displacement.
- Explicit LVGL 9.6.0/9.6.1 compatibility and bounded converted font bitmaps.
- Refreshed module images include the prepared runtime/parser/bus protection
  fixes and cross-task status snapshots.

The current standalone Home Assistant integration 0.1.34RC is bundled; this is
not a new HA integration release. Rotation controls require compatible MCU and
display firmware. See [display orientation](Display-Orientation.md),
[minimum RPM](FANIO_RPM_MONITORING.md) and [LVGL compatibility](Display-LVGL-9.6.1.md).

## Installation and Validation

Use the signed normal `.bin` for OTA. Use `*-merged.bin` only for initial USB
or web-flasher installation at address `0x0`. Select the exact board generation:
MCU-P4 PRE-V3 accepts full revisions 1-199; MCU-P4 PoE accepts 301-399.
MCU, display, S3 and P4 images are not interchangeable.

The owner confirmed both RGB displays with LVGL 9.6.1, live 0-to-180-to-0-degree
rotation and the WLAN update label on hardware. Host font tests compared more
than 65,000 glyph/kerning combinations, including the bounded A4-to-A8 path.
Source, configuration migration and browser-editor regression tests were run.
These are targeted regression checks, not a new long-term hardware qualification.

The community MCU-S3 application is 3,297,728 bytes and fits its current
3,342,336-byte OTA slot with about 44 KiB remaining. This release does not change
the partition layout.
