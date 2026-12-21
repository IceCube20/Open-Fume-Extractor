> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Verbindungsueberwachung Und EVT / Connection Monitoring And EVT

## Deutsch

MCU-Quellstand 2.1.80RC. Die Verbindungsueberwachung ist pro Modul-UID in der
MCU gespeichert. In der Modulliste erscheinen die Haken nur fuer unterstuetzte,
aktuell **online** befindliche Module, jetzt auch einheitlich bei Universal
RS232 und Modbus RTU.

Bei ausgeschalteter Verbindungsueberwachung eines optionalen Geraetes:

- Kein oranges EVT-Blinken allein wegen fehlender lokaler Verbindung.
- Die physischen Modul-LEDs sowie die virtuellen Modul-LEDs auf Status und
  Busdiagnose beruecksichtigen dieselbe Einstellung.
- Der rohe Verbindungsstatus, lokale Status-Entities und Fehlerdaten werden
  nicht geloescht/gefaelscht. Die MCU zeigt weiterhin getrennt/offline an.
- Filterwarnungen, andere echte Fehler, lokale Pruefsummen-/Protokollwarnungen,
  OFE-Busausfall und Firmwareupdate-Anzeigen bleiben erhalten.
- Eine fehlende Verbindung zum gewaehlten/benoetigten Hauptausgang bleibt ein
  Fehler, auch bei deaktiviertem Haken. Sie wird nicht stummgeschaltet.

Die virtuellen LEDs filtern auch alte Modul-Telemetrie konservativ: nur eine
eindeutig unterdrueckte Verbindungswarnung wird ausgeblendet. Kritische,
Firmwareupdate- und andere bekannte Warnereignisse bleiben sichtbar.

### Aktualisieren

Fuer die Hardware-LEDs benoetigen MCU und die betroffenen Module neue Firmware:

| Firmware | Neuer Quellstand |
|---|---|
| MCU-S3 / MCU-P4 / MCU-P4 PoE | 2.1.80RC |
| JBC FAE Bus | 1.1.74 |
| JBC USB | 1.1.90 |
| Weller Zero Smog | 1.1.88 |
| Universal RS232 | 1.0.84 |
| Modbus RTU | 1.0.71 |

Die vorhandenen Modul-Suffixe bleiben unveraendert. Fan/IO, Fan/IO Pro und die
Displays brauchen fuer diese Aenderung kein Update. Alte Modul-Firmware kennt
die physische LED-Unterdrueckung noch nicht, verarbeitet aber die bisherigen
LED-Sync-Felder unveraendert. Es wurde hier nichts geflasht oder veroeffentlicht.

### Protokoll Und Aufwand

Das bestehende `CMD_LED_SYNC`-Broadcast bleibt erhalten. Seine ersten sechs
Bytes (Zeit, LEDs an/aus, Helligkeit) sind unveraendert. Die neue Erweiterung:

| Offset | Inhalt |
|---|---|
| 6..7 | Marker 0xC7, Version 1 |
| 8..19 | 96-Bit-Maske: Verbindungswarnung stumm, Adressen 0x10..0x6F |
| 20..31 | 96-Bit-Maske: benoetigter Hauptausgang, gleiche Adresszuordnung |

Ein Bit pro Adresse, niederwertigstes Bit zuerst. Insgesamt 32 statt 6 Byte,
kein neues Telegramm pro Modul und keine neuen ACK-/Pollingtransaktionen.
Eine Aenderung des Hakens zieht den naechsten vorhandenen Broadcast vor.

Die Einstellung ist absichtlich nicht dauerhaft im Modul gespeichert. Nur
gueltige MCU-Synchronisation gilt, maximal acht Sekunden lang. Legacy-,
unbekannte oder veraltete Synchronisation schaltet auf den bisherigen,
warnenden Standard zurueck. Dadurch bleiben beim MCU-Wechsel keine alten
stummen Einstellungen haengen. Zugriff auf die Modulpolitik und LED-Berechnung
bleibt innerhalb der vorhandenen Bus-/Loop-Zustandssperre.

Native Tests pruefen alle 96 Adressen, getrennte Bitmasken, Legacy-/Versions-
und Laengenfehler, Ablauf/Timerueberlauf, die echten fuenf Empfaengerfunktionen,
MCU-/Modul-LED-Politik, Hauptausgangsschutz und erhaltene Rohdaten. Browser-
Tests pruefen die Offline-Haken fuer alle fuenf Typen. Physische Bus-/LED-Tests
und Benutzer-Builds bleiben noch erforderlich.

## English

MCU 2.1.80RC hides connection-monitor checkboxes when a module is offline,
including Universal RS232 and Modbus RTU. Muting an optional device connection
also suppresses its physical EVT connection warning and the corresponding
virtual module LED on Status/Bus Diagnostics. Disconnected status and raw
fault/entity data remain available; real faults, filter/protocol warnings,
firmware updates and required-main-output errors are not suppressed.

The existing LED-sync broadcast has a backward-compatible six-byte prefix and
a versioned 26-byte extension containing muted/required address bitmaps. No
per-module requests are added. Updated modules forget the policy after eight
seconds or a legacy/malformed synchronization, avoiding stale muting after
switching MCUs. Update the MCU and five modules listed above for physical LEDs.
No device was flashed or release published. Hardware validation is pending.
