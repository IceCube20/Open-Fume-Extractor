# Open Fume Extractor 2.2.6RC

Stable GitHub release with a shared module/display CLI, bounded remote display
commands, reset/fault/core-dump diagnostics and the offline OFE Crash Viewer.
Community MCU packages contain no Developer mode or private configuration.
Existing partition layouts and render defaults are unchanged.

## Firmware

| Target | Version |
| --- | --- |
| MCU-S3 / MCU-P4 PRE-V3 / MCU-P4 PoE V3.1+ | 2.2.6RC |
| JBC FAE Bus | 1.1.79RC |
| JBC USB | 1.1.95RC |
| Fan/IO | 1.1.90RC |
| Fan/IO Pro | 1.1.85RC |
| Weller Zero Smog | 1.1.93RC |
| Universal RS232 | 1.0.89beta |
| Modbus RTU | 1.0.76beta |
| QSPI 320x480 display | 1.4.64RC |
| ST7796 320x480 display | 1.0.74RC |
| S3 RGB 800x480 display | 1.4.94RC |
| P4 RGB 800x480 display | 1.0.55RC |

Universal/Modbus retain their beta firmware suffixes; the GitHub release itself
is not marked as a prerelease. The native HA integration remains 0.1.34rc1.

## Deutsch

- Alle sieben Busmodule und vier Displays bieten eine lokale CLI und eine
  einheitliche Hilfe. Der MCU-Web-Reiter **CLI** erreicht die MCU selbst und
  unterstützte Nodes über deren OFE-Verbindung, einschließlich WLAN-Displays.
- Die vier Displays verwenden für entfernte Befehle ihren lokalen CLI-Parser.
  Längere Ausgaben werden seitenweise übertragen. GUI-nahe Befehle laufen nicht
  im Bus-Task; Render-/Tile-Neustarts werden erst nach der Rückmeldung ausgeführt.
  Abbrechen macht bereits ausgeführte Befehle nicht rückgängig.
- Die Lüfteranimation aller vier Displays wird alle 16 statt 33 ms abgetastet.
  Drehgeschwindigkeit, Optik und gespeicherte Renderprofile bleiben unverändert.
- `resetinfo` zeigt Resetgrund, aktuelle Firmware und einen nicht dauerhaften
  RTC-Bootzähler. `faults` unterscheidet lokale Geräteverbindung, Rohfehlerbits
  und MCU-Alarmpolitik. Die Anzeige ist keine historische Ereignisliste.
- `crash` liest vorhandene Flash-Core-Dumps; `crash download` und **Absturzbericht**
  übertragen sie über die MCU-Web-CLI in begrenzten, geprüften Blöcken. Die
  Partitionen werden weder verschoben noch gelöscht. Ein Dump kann älter als
  die aktuelle Firmware sein, und nicht jeder Reset erzeugt einen Dump.
- Der [OFE Crash Viewer](../tools/crash-report-viewer/README.md) wählt Dump und
  passende ELF per Dateidialog, prüft die gespeicherte Build-Kennung und erzeugt
  einen lesbaren Bericht mit Text-/JSON-Export. Die Auswertung bleibt offline.
  Eigene markierte Temp-Ordner werden nach Prozessende, Fehler und Abbruch
  bereinigt; fremde Ordner und Eingaben bleiben unangetastet.

## English

- All seven bus modules and four displays expose a local CLI with consistent
  help. The MCU web **CLI** tab targets the MCU itself or supported nodes over
  their OFE connection, including paired WiFi displays.
- Remote display commands use the local parser and bounded paged replies.
  GUI-related commands do not execute in the bus task; render/tile restarts
  follow the reply. Cancellation does not undo commands already executed.
- Fan animation on all four displays is sampled every 16 rather than 33 ms,
  without changing its speed, appearance or stored render settings.
- `resetinfo`, `faults` and `crash` distinguish the last reset, current raw faults
  and retained crash data. Faults are a snapshot, not an event history.
- `crash download` and **Crash report** retrieve existing flash core dumps through
  the MCU CLI using bounded checked blocks. No partitions are changed or erased.
  Dumps may predate the current firmware; not every reset produces one.
- The [OFE Crash Viewer](../tools/crash-report-viewer/README.en.md) validates dump
  and ELF pairing, decodes locally and exports text/JSON. Its supervising process
  removes only its own marked workspace after worker/debugger exit, including
  errors and cancellation. Python 3.11+ and Espressif GDB are required; the ZIP
  includes setup instructions, not private dumps or decoder dependencies.

## Validation And Installation

The owner confirmed MCU/module/display CLI queries and download on hardware.
The viewer was tested against an archived P4 dump and matching ELF, with resolved
task names and source lines. Host regressions cover matching/stale tokens,
paging, malformed transfers, checksum errors, firmware-version gates, decoder
failures, cancellation, exports, workspace ownership and Windows file locks.
These tests do not establish the root cause of old watchdog dumps or replace
long-term testing of every target combination.

See [Deutsch](de/node-crash-diagnostics.md) / [English](en/node-crash-diagnostics.md).
Keep the ELF from the exact crashed build. Dumps and reports can contain
credentials; do not publish them without review. The crash `.bin` is not firmware.

Use signed normal firmware `.bin` files for OTA, and `*-merged.bin` only for full
USB installation at `0x0`. P4 PRE-V3 revision limits remain 1-199; P4 PoE limits
remain 301-399. HTTPS remains disabled by default. MCU-S3 devices still using the
old partition table need the previously documented one-time 5-MiB-slot migration
with backup, full erase and USB flashing. Already migrated devices do not need
another erase. Version numbers alone do not prove which layout is installed.
