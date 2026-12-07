# OFE Sound-Editor

[English quick start](#english-quick-start)

`index.html` direkt im Browser oeffnen. Keine Installation, kein Server und
keine Internetverbindung erforderlich. Den gesamten Ordner zusammenlassen.

## Bedienung

1. Eine Klangvorlage waehlen oder mit einem leeren Sound beginnen.
2. Toene und Pausen anlegen. Den ausgewaehlten Schritt im rechten Bereich
   bearbeiten: Frequenz/Note, Klangform, Dauer und individueller Pegel.
3. Mit den Pfeilen umsortieren; Kopieren, Loeschen, Rueckgaengig und
   Wiederherstellen sind ebenfalls verfuegbar.
4. Probehören, auf Wunsch in einer Schleife. Der Gesamtpegel beeinflusst
   sowohl die Vorschau als auch die exportierte Datei. Zunaechst leise testen.
5. **WAV exportieren** und die Datei in der MCU unter Netzwerk/System im
   Bereich fuer eigene Sounds in einen der vier Soundplaetze importieren.
   Browser-, USB- und SD-Import verwenden dieselbe WAV-Datei.

## Dateien

- Export: unkomprimiertes WAV, PCM signed 16 Bit, Mono, 16.000 Hz.
- Maximale Dauer: 10 Sekunden, maximal 64 Schritte. Jeder Schritt dauert
  10 bis 5.000 ms. Bei Erreichen der Grenzen wird nichts still abgeschnitten.
- Das Disketten-Symbol speichert das bearbeitbare Projekt als
  `*.ofesound.json`. Das Ordner-Symbol oeffnet diese Projektdatei wieder.
- Projektdateien sind keine direkt importierbaren MCU-Sounds.
- Der aktuelle Entwurf wird im lokalen Browserspeicher wiederhergestellt,
  soweit der Browser lokalen Seiten diesen Speicher erlaubt. Eine exportierte
  Projektdatei ist die verlaessliche Sicherung. Es gibt keine Datenuebertragung.

Die elf Vorlagen orientieren sich an den eingebauten MCU-Klangfolgen. Der
Editor erzeugt eine eigene, hochwertige WAV-Synthese, keine bitidentische
Emulation des Firmware-Synthesizers. Eigene Sounds benoetigen nur einen
Sound-Import, keine Aenderung oder Neukompilierung der MCU-Firmware.

## Technik

Sinus, Gong, bandbegrenztes Dreieck und weiches Rechteck; kurze Ein- und
Ausblendungen vermeiden harte Spruenge. Vorschau und Export verwenden
dieselben Samples. Die Vorschau startet nur nach einem Klick. Ein externer
Audio- oder Mikrofonzugriff ist nicht erforderlich.

`engine.js` enthaelt die reine Synthese, Projektpruefung und WAV-Ausgabe.
`app.js` und `style.css` enthalten die Browseroberflaeche. Lucide-Symbole sind
lokal gebuendelt; Lizenz siehe `LICENSE.lucide`. `logo.png` stammt aus den
vorhandenen OFE-Projektassets. Die MCU-Firmware wird durch das Tool nicht
veraendert und das Tool stellt selbst keine Verbindung zur MCU her.

## Pruefung

`node tools/tests/test_sound_editor.cjs` prueft die Synthese und Dateigrenzen.
Mit `--browser` werden zusaetzlich lokale Edge/Playwright-Tests auf Desktop
und Handy ausgefuehrt. Playwright muss fuer diesen Entwicklertest vorhanden
sein; fuer das Tool selbst ist es nicht erforderlich.

## English Quick Start

Open `index.html` directly in a modern browser, or use the GitHub Pages version.
The editor UI is German. Keep the whole directory together for offline use.
Choose a template, edit notes and pauses, set frequency/waveform/gain/duration,
and preview with the play button. The repeat button loops playback.

**WAV exportieren** downloads a canonical MCU-compatible WAV: 16 kHz, mono,
16-bit PCM, no more than ten seconds. Import that file into one of the MCU's
four custom sound slots via browser, USB or SD. No firmware rebuild is needed.
The disk icon exports an editable JSON project; the folder icon reopens one.
Those project files are not MCU audio clips. The editor makes no network or
device requests and records no microphone audio. Test at low speaker volume.
