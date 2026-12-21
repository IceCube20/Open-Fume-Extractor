> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Eigene Sounds Und Gong / Custom Sounds And Gong

## Deutsch

Quellstand MCU 2.1.79RC, fuer beide Waveshare P4-Profile. Der S3 bleibt ohne
Audiofunktion. Die Firmware wurde fuer diese Aenderung nicht auf ein Geraet
geflasht; Lautsprecher, USB-/SD-Hardware und Laufzeit muessen noch getestet
werden.

### Bedienung

Unter **Netzwerk/System -> Audio -> Eigene Sounds** stehen vier Soundplaetze
bereit. **Importieren** waehlt eine Datei vom PC/Handy. **USB / SD** oeffnet
den bestehenden Dateibrowser mit Laufwerks- und Ordnerauswahl. Beide Wege
verwenden denselben Konverter und dieselbe sichere Uploadstrecke.

Quelldateien: maximal **2 MiB**, Audiodauer maximal **10 Sekunden**. WAV und
MP3 sind die bevorzugten Formate. OGG, M4A, AAC und FLAC funktionieren nur,
wenn der jeweilige Browser sie decodieren kann. Eine Dateiendung allein reicht
nicht: nicht decodierbare oder zu lange Dateien werden abgewiesen.

Der Browser wandelt in unkomprimiertes Mono-PCM mit 16 Bit/16 kHz um. Auf der
MCU bleibt die Ausgabe damit ohne MP3-Decoder und ohne Dateizugriffe waehrend
des Abspielens. Die Umwandlung benoetigt keine Internetverbindung.

Nach dem Import **Eigener Sound 1..4** bei Start, Warnung, Fehler oder kritischem
Fehler auswaehlen und **Audio uebernehmen**. Jeder Platz besitzt Probehören
und Loeschen. Probehören nutzt den aktuellen Lautstaerkeregler. Der Slotname
ist fest; Dateinamen werden nicht als Pfad auf der MCU verwendet.

Die Sounds liegen im internen LittleFS und bleiben nach Neustart und einem
normalen OTA-Update erhalten. USB/SD muessen dafuer nicht angeschlossen
bleiben. Formatieren/Loeschen des Dateisystems entfernt die Sounds. Das
Konfigurationsbackup enthaelt nur die Zuordnungen, nicht die Audiodateien;
die Originaldateien deshalb behalten.

### Grenzen Und Fehlerschutz

- Je Platz maximal 320044 Byte WAV, fuer vier geladene Sounds zusammen rund
  1,22 MiB PSRAM. Ein laufender Import braucht maximal einen weiteren Puffer
  gleicher Groesse. Keine Allokationen pro Audioframe.
- Ein abgespielter Platz kann nicht gleichzeitig ersetzt/geloescht werden.
  Andere Plaetze und normale synthetische Toene bleiben unabhaengig.
- Bei leerem/belegtem eigenem Soundplatz verwendet die automatische
  Alarmierung den jeweiligen Standardton. Die Zuordnung bleibt gespeichert.
  Probehören eines nicht verfuegbaren Platzes meldet einen Fehler.
- Uploadgrenzen und WAV-Header werden auch auf der MCU geprueft. Dateipfade
  sind fest auf vier Slots begrenzt. Import und Loeschen verlangen dieselbe
  Authentifizierung, Origin- und CSRF-Pruefung wie die Audioeinstellungen.
- Erst vollstaendig schreiben, schliessen, byteweise zuruecklesen und dann
  die bisherige Datei per LittleFS-Rename ersetzen. Fehler vor dem Ersetzen
  lassen die alte Datei und deren Abspielpuffer bestehen. Unfertige
  temporaere Dateien werden beim Start entfernt.
- Abgebrochene/30 Sekunden inaktive Uploads geben den temporaeren Puffer und
  den Soundplatz frei. Abbrechen waehrend der letzten Speicherphase kann
  trotzdem mit einer fertig gespeicherten Datei enden: den angezeigten Stand
  danach pruefen. Updates blockieren neue Soundimporte.

Der bisherige Glockenton ist jetzt ein weicher, zweistufiger **Gong** mit
Obertoenen und abklingender Lautstaerke. Er ist selbst synthetisiert, keine
originale VW-Aufnahme. Seine Auswahl-ID 6 bleibt gleich, vorhandene
Zuordnungen werden uebernommen. Die vier eigenen Plaetze verwenden IDs 12..15;
das sieben Byte grosse Einstellungsformat v2 bleibt unveraendert.

### Verifikation

Native Tests verwenden den echten WAV-Parser, Player, Slot-Speicher und die
Multipart-Handler mit fehlerinjiziertem Dateisystem: korrupte Header, ueberlange
Dateien, Teiluploads, falsche Token, Timeout/Timerueberlauf, Speicherfehler,
Schreib-/Lese-/Rename-/Loeschfehler, belegte Plaetze, Neustart-Laden und vier
maximal grosse Clips. Abgebrochene Importe duerfen keine PCM-Puffer verlieren.

Playwright prueft die echten DE/EN-Formulare in Hell/Dunkel bei 320/390/1366 px
und verwendet den echten Web-Audio-Konverter mit 44,1-kHz-Stereo- und
48-kHz-Mono-WAV. USB-/SD-Dateiauswahl wird am bestehenden Picker-Aufruf
angebunden getestet, nicht als physischer Stick simuliert. Ein akustischer
Hardwaretest und Messungen von Stack/CPU/Bus unter Import bleiben erforderlich.

## English

Both P4 MCU profiles offer four custom sound slots in **Network/System ->
Audio**. Import from the browser's local file chooser or the existing USB/SD
picker, preview/delete a slot, then select Custom sound 1..4 for an event and
Apply audio. Maximum input size is 2 MiB and maximum duration 10 seconds.
WAV/MP3 are preferred; other listed formats depend on browser decoder support.

The browser converts locally to mono 16-bit/16-kHz PCM WAV. The MCU validates
the canonical container, verifies the staged flash write and atomically
replaces the fixed slot file. Loaded PSRAM buffers avoid filesystem/decoder
work during playback. A playing slot cannot be replaced. Failed or abandoned
imports preserve the previous sound and release temporary buffers. If a custom
clip is missing/busy, automatic events use their built-in fallback sound.

Files persist across ordinary OTA/reboot but are not embedded in configuration
JSON backups. Keep the originals. The built-in Gong is an original synthesized
two-tone decaying chime, not a copied VW recording. Hardware acoustic and
performance validation is still required; no device was flashed here.

## References

- [Web Audio offline rendering](https://developer.mozilla.org/en-US/docs/Web/API/OfflineAudioContext/startRendering)
- [LittleFS persistence and atomic operations](https://github.com/littlefs-project/littlefs)
