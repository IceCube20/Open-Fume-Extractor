> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# P4-Audio / P4 Audio (2.1.78RC source)

## Ergaenzung 2.1.78RC / 2.1.78RC Update

Die Startmelodie besitzt jetzt einen eigenen, begrenzten Warteschlangenplatz.
Sie wird nach der Einrichtung beim ersten normalen MCU-Schleifendurchlauf
angefordert. Die 15 Sekunden Anlaufzeit gelten nur noch fuer Alarme, die
zusaetzlich auf das Ende des ersten laufenden Scans warten.
Die ersten Warnungen und normalen Fehler werden danach abgespielt, statt die
Startmelodie noch vor der Ausgabe zu ueberschreiben. Nur ein kritischer Alarm
darf weiterhin vorzeitig unterbrechen. Audio muss bereits vor dem Neustart
aktiviert und gespeichert sein; Startton Aus oder Lautstaerke 0 bleiben stumm.

Sechs weitere Muster: Glockenton, Dreifachton, Hinweissignal, Wechselalarm,
Bestaetigung und Sonar. Insgesamt elf Klangmuster plus Aus. Vorhandene
Auswahlwerte bleiben gleich. Die sieben Byte grosse Einstellung verwendet
Formatversion 2 und liest Version 1 weiterhin. Gespeicherte Einstellungen
werden beim Update uebernommen; Firmware 2.1.77 kann das neue NVS-Format nicht
lesen und faellt bei einem Downgrade auf Audio aus zurueck.

Eigene Audiodateien sind weiterhin nicht importierbar. Ein kuenftiger Import
kurzer WAV-Dateien (unkomprimiertes PCM, 16 Bit, mono, 16 kHz) waere passend
zur vorhandenen Ausgabe. MP3/AAC/OGG brauchen dagegen zusaetzliche Decoder.
Es gibt in diesem Stand weder einen Uploadpfad noch Dateiwiedergabe.

English: startup is requested on the first normal loop after setup, without
waiting for the 15-second alarm/initial-scan grace. It has a dedicated bounded
queue slot. Initial warnings/errors
follow the melody; critical alarms may still preempt it. Six additional
patterns are available, with unchanged existing IDs. Settings format v2
retains the seven-byte record and reads v1. Older firmware defaults to audio
off when it encounters a v2 record. File import is not implemented; short
uncompressed 16-bit mono 16 kHz PCM WAV would be a suitable future format.

## Deutsch

Die Waveshare MCU-P4 PRE-V3 und MCU-P4 PoE V3.1+/V3.2 erhalten unter
**Netzwerk/System -> Audio** eine abschaltbare Lautsprecherausgabe.
Der S3 besitzt diese Funktion nicht. Neu kompilieren: die beiden P4-Sketches;
Module und Displays benoetigen wegen Audio kein Update.

- Standard: ausgeschaltet, Lautstaerke 20 %, kritische Alarme nur einmal.
- Getrennte Auswahl fuer Start, Warnung, Fehler und kritischen Fehler:
  Aus, Signalton, Doppelton, aufsteigend, absteigend, Melodie, Glockenton,
  Dreifachton, Hinweissignal, Wechselalarm, Bestaetigung oder Sonar.
- Der Play-Button spielt die ausgewaehlte Vorschau mit der eingestellten
  Lautstaerke, auch bei deaktiviertem automatischem Audio. Erst **Audio
  uebernehmen** speichert dauerhaft. Audio ist auch im Konfigurationsbackup.
- Kritische Alarme koennen einmalig oder alle 15/30/60/120 Sekunden erklingen.
  Fehler eines benoetigten Hauptausgangs sind kritisch; andere Modulfehler
  erhalten den Fehlerton. Die bestehende Verbindungsueberwachung und deren
  Unterdrueckung bleiben massgeblich. Fehlende Hauptauswahl ist eine Warnung.
- Kein neuer Ton bei jeder Statusabfrage: UID, neue Fehlerbits und Eskalation
  bestimmen neue Ereignisse. Niedrigere/gleiche Ereignisse innerhalb zweier
  Sekunden werden zusammengefasst. Behebungen bleiben stumm.
- Start erfolgt nach der Einrichtung; Alarme warten mindestens 15 Sekunden
  und bis der erste laufende Scan abgeschlossen ist.
  Ein hoeher priorisierter Alarm kann die Startmelodie unterbrechen/ersetzen.
  Geplante Firmwareupdates und die erste 15-Sekunden-Wiederanlaufphase eines
  Moduls werden unterdrueckt; danach zaehlt eine ausbleibende Verbindung wieder.

### Hardware

| Funktion (beide P4-Boards) | GPIO / Wert |
|---|---|
| Codec | ES8311, I2C-Adresse 0x18 |
| Codec SDA / SCL | 7 / 8 |
| I2S MCLK / BCLK / LRCK / Daten zum Codec | 13 / 12 / 10 / 9 |
| ADC-Daten (nicht verwendet) | 11 |
| Lautsprecherverstaerker freigeben | 53, High aktiv |

Diese Pins sind fuer beide Profile gegen eine freie Status-LED-Zuweisung
gesperrt. Den vorgesehenen Lautsprecheranschluss verwenden, nicht direkt einen
Lautsprecher an einen GPIO anschliessen. Lautsprecher und Versorgung nach den
Angaben zum jeweiligen Waveshare-Board auswaehlen, zuerst leise testen.

### Ressourcen Und Test

Ein eigener Task (Prioritaet 1, Core 0, 6144 Byte Stack) wird erst bei der ersten
Wiedergabe angelegt. Codec und I2S besitzen nur diesen einen Besitzer. Der
Task bleibt danach bestehen und schlaeft ohne Wiedergabe. Die MCU-Schleife
bewertet Alarme alle 250 ms, ohne dort Codec-/I2S-Zugriffe auszufuehren.
PCM: 16 kHz, 16 Bit, zwei identische Kanaele; feste Notentabellen,
keine Datei-/Netzwerkzugriffe und keine Allokationen pro Ton. I2S nutzt vier
160-Frame-DMA-Puffer. Bus-/CPU-Latenzen auf echter Hardware bleiben zu messen.

Codecfehler werden angezeigt, Ressourcen freigegeben und neue
Initialisierungsversuche fuer 30 Sekunden begrenzt. Die Vorschau ist
authentifiziert/CSRF-geschuetzt und auf eine Anforderung je 500 ms begrenzt.
Bei Lautstaerke 0 bleiben automatische Toene stumm.

Die synthetischen Toene sind kein zertifiziertes Sicherheitsalarmsystem.
Es gibt keinen Alarm bei ausgefallener MCU/Versorgung und keine Garantie,
dass ein Lautsprecher angeschlossen oder hoerbar ist. Keine WAV-Dateien und
keine eigenen USB-/SD-Klaenge in dieser ersten Version.

Automatisiert geprueft: Notenlaengen, Stereo, Pegel, Lautstaerke,
Alarmflanken/-wiederholung einschliesslich Timerueberlauf, NVS-Roundtrip und
Schreibfehler, Backup-/Formularvalidierung, DE/EN-Formulare auf Desktop/Mobil
und SDK-Syntax. Akustische Funktion, Verstaerkergeraeusche, Stackreserve und
Bus-/Netzwerklatenz muessen an beiden Boards getestet werden. Kein Geraet
wurde fuer diese Aenderung geflasht.

## English

Both Waveshare P4 MCU profiles offer **Network/System -> Audio**, disabled by
default at 20 % volume. Select a separate startup, warning, error and critical
sound, including Off. Preview uses the unsaved selection/volume and works even
when automatic audio is disabled; Apply persists the complete settings record.
Settings are included in configuration backups. S3 has no audio UI/worker.

Required main-output errors are critical, other module errors use the error
sound. Existing connection-monitoring policy applies. New UIDs, added fault
bits and severity increases trigger sounds, not every status poll. Critical
repeat options are once or every 15/30/60/120 seconds. Planned updates and the
initial module recovery grace period are quiet. Startup plays after setup;
alarms wait at least 15 seconds and until the initial running scan completes.
Only critical alarms may preempt the startup melody.

The lazily created 6 KiB worker owns ES8311/I2S and sleeps between sounds.
The main loop only evaluates alarm edges every 250 ms. Fixed, integer-generated
16 kHz stereo tones use bounded buffers and no per-tone heap allocation.
Hardware wiring is in the table above. No microphone recording path is opened.
Hardware sound/latency/stack validation remains required on both carriers.
This is not a certified safety alarm and cannot report power/MCU failure.

## Sources And License

- [Waveshare PRE-V3 documentation](https://docs.waveshare.com/ESP32-P4-Module-DEV-KIT)
- [Waveshare PoE documentation](https://docs.waveshare.com/ESP32-P4-WIFI6-POE-ETH)
- [Waveshare audio example](https://github.com/waveshareteam/ESP32-P4-Platform/blob/main/examples/arduino/examples/Audio_Playback/Audio_Playback.ino)
- [Espressif ES8311 driver, pinned source](https://github.com/espressif/esp-bsp/tree/901d9481034e2095a2faf8a72f4ecf05680ddd71/components/es8311)

The ES8311 driver is Apache-2.0, copyright Espressif Systems. See
`src/audio/LICENSE` and `src/audio/UPSTREAM.json` for provenance, source hashes
and the local IDF new-I2C adaptation. Both generated P4 sketches carry these
files. No SDK/library installation is changed.
