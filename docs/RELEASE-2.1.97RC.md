> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Open Fume Extractor 2.1.97RC

Stable GitHub release with refreshed firmware for all three community MCUs,
all seven interface modules and all four displays. Community MCU images exclude
private configuration and developer functionality; local Developer builds are
not published. Universal RS232 and Modbus retain their existing beta suffixes.

## Firmware

| Target | Version |
| --- | --- |
| MCU-S3 / MCU-P4 PRE-V3 / MCU-P4 PoE V3.1+ | 2.1.97RC |
| JBC FAE Bus | 1.1.77RC |
| JBC USB | 1.1.93RC |
| Fan/IO | 1.1.87RC |
| Fan/IO Pro | 1.1.83RC |
| Weller Zero Smog | 1.1.91RC |
| Universal RS232 | 1.0.87beta |
| Modbus RTU | 1.0.74beta |
| S3 RGB 800x480 display | 1.4.89RC |
| P4 RGB 800x480 display | 1.0.49RC |
| QSPI 320x480 display | 1.4.59RC |
| ST7796 320x480 display | 1.0.69RC |

See [firmware downloads and checksums](FIRMWARE.md). No partition layout or
bus-protocol change is introduced by this release.

## Deutsch

- Modul-LEDs: Allgemeine LED-Synchronisation, Lokalisierungs- und Such-Broadcasts
  allein schalten ein bisher nicht angesprochenes Modul nicht mehr auf grün.
  Erst eine direkt adressierte MCU-Anfrage stellt den Verbindungsstatus her.
  Danach halten gültige LED-Sync-Nachrichten die Verbindung aufrecht. Nach dem
  Acht-Sekunden-Timeout ist erneut eine direkte Ansprache nötig. Dies erfordert
  neue **Modul- und Display-Firmware**, nicht nur ein MCU-Update.
- Manuelle Modulsuche: Vollständige UID- und Legacy-Suche vor dem INFO-Durchlauf,
  Erhalt der gespeicherten Identitäten bis zum Scan-Ende und Schutz vor einem
  gleichzeitig anlaufenden JOIN-Scan. Globale Bus-Traces erfassen die
  Discovery-Broadcasts und Antworten zur besseren Fehlereingrenzung.
- Scan und Adressvergabe: HTTP-Fehler werden angezeigt, doppelte Klicks
  blockiert und Hinweise mit Abstand unter den Buttons angeordnet. Eine
  Scan-ID verbindet die Rückmeldung mit dem tatsächlichen Abschluss; danach
  verschwinden Hinweis und Leerraum. Fehlermeldungen bleiben zehn Sekunden.
- Deutsche Texte in MCU und allen vier Displays: fehlende Umlaute in
  Importmeldungen, Logikdesigner und Fehler-/Diagnoseanzeigen ergänzt.
- Sprachwahl bleibt beim Neuladen erhalten. USB/SD-Bedienelemente und
  Expertenansichten folgen der gewählten Sprache; die Theme-Auswahl bleibt
  nach dem Speichern nicht mehr als ungespeichert markiert.
- Universal- und Modbus-Profile lassen sich neben dem Browser auch über den
  USB/SD-Dateiauswahldialog importieren. Ein Import bleibt zunächst ein Entwurf
  und wird erst mit der normalen Speicheraktion ins Modul geschrieben.
- Die virtuelle gelbe LAN-Aktivitäts-LED hat bei viel Verkehr sichtbare
  Dunkelphasen. Sie bleibt eine aus Netzwerkereignissen abgeleitete Anzeige,
  keine direkte Kopie des elektrischen PHY-LED-Signals.

## English

- Module OFE LEDs require an addressed MCU request before indicating a link.
  Broadcasts maintain an established link but cannot establish it initially or
  revive it after the eight-second timeout. Update the modules and displays,
  not just the MCU, to obtain this behavior.
- Manual scans perform full UID/legacy discovery before INFO polling and keep
  remembered identities until completion. A pending JOIN does not replace an
  active scan. Global traces now include discovery requests and replies.
- Scan/address buttons check HTTP errors, prevent duplicate submissions and
  track completion by scan ID through existing status polling. Running feedback
  clears at completion; error messages expire after ten seconds.
- Corrected German umlauts across the MCU web UI and all four displays.
- Persistent language choice, translated USB/SD actions and clean theme-selector
  state. Universal/Modbus profile imports support both browser files and USB/SD;
  imported drafts still require an explicit save to the module.
- LAN activity visualization retains visible off phases under sustained traffic.

## Validation and Installation

The owner confirmed the corrected module LED behavior and German text on real
hardware. Native tests exercise the receive prologues of all eleven modules,
including foreign/addressed traffic, broadcast-only startup, timeout/reconnect
and timestamp wrap. Connection-monitor, locate-popup, display fault-decoder,
scan-lifecycle, status-snapshot and desktop/mobile browser regressions were run.
These targeted checks do not replace long-term hardware validation.

The existing Home Assistant integration 0.1.34rc1 is bundled unchanged; this is
not a new standalone integration release. HTTPS remains disabled by default.

Use the signed normal `.bin` for OTA and `*-merged.bin` only for an initial
USB/web-flasher installation at address `0x0`. Select the exact board: MCU-P4
PRE-V3 uses silicon revisions 1-199; MCU-P4 PoE uses 301-399. MCU, module,
display, S3 and P4 images are not interchangeable. Back up configuration first.

The community MCU-S3 application image is 3,305,088 bytes and fits its current
3,342,336-byte OTA slot with 37,248 bytes (about 36 KiB) remaining. Flash space
is tight; this is not a measurement of runtime heap or PSRAM usage.
