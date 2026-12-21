> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Open Fume Extractor 2.1.82RC

Regular/stable GitHub release, not a prerelease. RC/beta firmware labels remain
unchanged. This release consolidates changes since 2.1.76RC. Public MCU images
are community builds: no private configuration, developer access or default HTTPS.

## Deutsch

- MCU-S3, MCU-P4 PRE-V3 und MCU-P4 PoE erhalten 2.1.82RC. Die getrennten Chip-,
  Revisions- und Flashlayout-Pruefungen bleiben erhalten.
- P4-Audio: konfigurierbare Start-, Warnungs-, Fehler- und kritische Signale;
  Lautstaerke, Abschaltung, Klangwahl und Probehören in Netzwerk/System.
  Eigene Sounds koennen per Browser, USB oder SD in vier dauerhafte Plaetze
  importiert werden. Der Audiostart wurde korrigiert.
- Der neue [OFE Sound-Editor](../tools/sound-editor/README.md) erzeugt passende
  WAV-Dateien: elf Vorlagen, editierbare Tonfolgen und Pausen, Frequenz, Pegel,
  Klangformen und Hüllkurve, Vorschau, Projektdateien und WAV-Export.
  Lokal ohne Installation oder direkt ueber GitHub Pages; keine MCU-Verbindung.
- Ein Zielscheiben-Button in der Modulliste lokalisiert einzelne Module.
  Ihre EVT-LED blinkt blau/weiss; alle vier Displayvarianten zeigen zusaetzlich
  ein mittiges Popup mit blinkendem Rahmen und Lokalisierungstext.
  Dunkle Displays werden waehrenddessen wachgehalten. Kritische Fehler und
  Updates haben Vorrang. Ohne Erneuerung endet die volatile Markierung innerhalb
  von acht Sekunden; keine dauerhafte Speicherung.
- Der 500-ms-Refresh verschluckt erste Klicks/Fingertipps auf Verbindungswarnungs-
  Haken und Lokalisierung nicht mehr. Zeilen folgen der Seriennummer, Controls
  behalten ihre Identitaet, alte Statusantworten werden verworfen. Unabhaengige
  Modulaktionen blockieren sich nicht mehr gegenseitig.
- Abgeschaltete optionale Verbindungswarnungen unterdruecken die orange EVT-
  Anzeige am Modul und in MCU-Status/Busdiagnose. Der rohe Getrennt-Zustand bleibt
  sichtbar. Ausgewaehlte/erforderliche Hauptausgaenge behalten ihren Fehlerschutz.
  Offline-Module zeigen keine Verbindungsmeldungs-Checkbox mehr.
- Alle elf Modul-/Display-Exporte wurden mit dem Quellstand abgeglichen.
  Fuer Lokalisierung/EVT-Korrekturen auch die betroffenen Module/Displays
  aktualisieren. Fuer den reinen Klick-Fix reicht die MCU.

## English

- Separate MCU-S3, P4 PRE-V3 and P4 PoE community images retain chip/revision and
  flash-layout protection. HTTP stays the public default; MQTT TLS is independent.
- P4 audio supports configurable startup/alarm sounds, volume, disable/test,
  builtin tone choices and four persistent custom clips imported via browser,
  USB or SD. The startup playback path was corrected.
- The offline-capable Sound Editor provides eleven templates, note/pause editing,
  envelopes, individual/overall gain, preview/loop, editable JSON projects and
  MCU-compatible 16 kHz mono 16-bit PCM WAV export, bounded to ten seconds.
  No firmware rebuild is needed to import an exported sound.
- Locate buttons select modules by UID. EVT alternates blue/white; all four
  displays also show a centered text popup with a blinking border. Backlight
  sleep is inhibited while locating. Updates/critical faults take priority.
  Location state is volatile and expires without MCU refresh.
- Stable UID-keyed table nodes and request revisions prevent lost first
  mouse/touch/keyboard actions and stale status from undoing acknowledged
  connection-monitoring or locate changes. Different UIDs have independent locks.
- Muted optional downstream connection warnings no longer flash physical/virtual
  EVT orange. Raw link state remains visible; required-output and unrelated-fault
  protection stay active. Offline modules hide optional monitor checkboxes.
- The native HA integration remains 0.1.32rc3; its unchanged package is included.
  C6 approvals and firmware pins are unchanged by this release.

## Downloads and Validation

Use the [web flasher](https://icecube20.github.io/Open-Fume-Extractor/) for exact
board selection. Signed application `.bin` files are for OTA; merged images are
for initial USB flashing at `0x0`. Never interchange MCU boards or display types.
See [versions](Firmwarestaende.md) and [checksums](FIRMWARE.md).

- [Sound Editor online](https://icecube20.github.io/Open-Fume-Extractor/tools/sound-editor/)
- [Portable Sound Editor ZIP](../tools/OFE-Sound-Editor.zip)
- [P4 audio and custom clips](MCU-Audio-Import-2.1.79RC.md)
- [Connection monitoring and EVT](Connection-Monitor-EVT-2.1.80RC.md)
- [Locate protocol and display popup](Module-Locate-2.1.81RC.md)
- [First-click regression fix](Module-List-Controls-2.1.82RC.md)

Source regressions: 491 tests, one intentionally skipped. Native tests exercise
real locate transport/receivers, lease expiry, priority, popup state and bounded
allocation cleanup. Browser checks cover first-click/tap/key behavior under
polling, stale responses, concurrent UIDs and 320-1920px layouts. Sound Editor
tests cover preview, canonical WAV output, invalid/hostile JSON and offline use.
These are not a claim of long-duration hardware qualification for every board.

The MCU-S3 application fits the existing OTA slot but uses about 98% of its
3,342,336-byte allowance (application image: 3,286,480 bytes before the OFE
signature trailer). This is application-slot usage, not total 16 MB flash or
runtime heap usage. Partition layouts are unchanged; future growth needs care.
