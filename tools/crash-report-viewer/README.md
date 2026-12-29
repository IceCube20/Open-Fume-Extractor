# OFE Crash Viewer

[English](README.en.md)

Windows-Desktoptool zur lokalen Auswertung von ESP32-, ESP32-S3- und ESP32-P4-Core-Dumps. Keine Verbindung zur MCU, kein Flashen und kein Upload.

1. `Start-OFE-Crash-Viewer.cmd` doppelklicken.
2. Unter **Crash-Dump** die mit `crash download` geladene `.bin` auswählen.
3. Unter **Firmware-ELF** die `.elf` genau des abgestürzten Builds auswählen.
4. **Bericht erstellen** drücken. **Text exportieren** und **JSON exportieren** speichern den Bericht.

Ohne ELF gibt es eine Prüfung des Dumps und seiner Build-Kennung, aber keine symbolisierte Aufrufkette. Eine nicht passende ELF wird ausdrücklich abgelehnt; das Tool erzeugt damit keine scheinbar gültige Quellcodezuordnung. SDKs speichern teilweise nur ein Präfix des ELF-Hashes. Diese Zuordnung ist keine Authentizitätsprüfung.

## Voraussetzungen

- Python 3.11 oder neuer mit Tkinter (unter Windows normalerweise enthalten).
- Espressif `esp-coredump` 1.19.0. Das Tool verwendet zuerst `OFE_CRASH_DECODER_PATH`, dann `.decoder`, danach den vorhandenen Projektdecoder in `tools/tests/build-checks/display-watchdog-python`. Sonst wird eine installierte Python-Version des Pakets genutzt.
- Espressif GDB aus dem Arduino-ESP32-Boardpaket. Automatische Suche im Standardordner von Arduino15; bei abweichender Installation über **Debugger** die passende EXE auswählen. ESP32 und S3 brauchen ihren jeweiligen Xtensa-GDB, P4 braucht RISC-V-GDB.

Falls der Decoder fehlt, **Decoder installieren.cmd** starten. Erst nach Bestätigung lädt dieses separate Installationsskript Python-Pakete von PyPI in den lokalen `.decoder`-Ordner. Vorhandene Python-/Arduino-Pakete werden nicht überschrieben. Die Auswertung selbst bleibt offline. Das Tool benötigt keine Administratorrechte und keinen laufenden lokalen Webserver.

Alternativ mit einer bereits eingerichteten Python-Umgebung `python crash_viewer.py` starten. Eingaben mit ungewöhnlichen Dateiendungen sind über den Filter „Alle Dateien“ auswählbar; die Dateiinhalte werden geprüft.

## Bericht lesen

- **Chip / Zuordnung:** erkannter Prozessortyp und Vergleich des gespeicherten ELF-Hash-Präfixes.
- **P4:** Espressifs strukturierte RISC-V-Analyse mit Zusammenfassung und JSON-Daten.
- **ESP32 / S3:** Espressifs `info_corefile` mit Tasks, Registern und Aufrufketten.
- **Decoder-Ausgabe:** zusätzliche Meldungen, etwa bei fehlenden Symbolen oder beschädigten Dumps.

Die Espressif-Ausgabe bleibt in ihrer ursprünglichen Sprache. Der Zeitpunkt im Bericht ist der Zeitpunkt der Auswertung, nicht der des Absturzes. Ein alter Dump kann Neustarts und Firmwareupdates überleben. Ein Backtrace allein beweist nicht die ursprüngliche Ursache einer Speicherbeschädigung.

ROM-Symbole werden nicht aus dem Internet nachgeladen; einzelne ROM-Frames können deshalb unaufgelöst bleiben. GDB-Autoload und Debuginfod sind deaktiviert. Nur eigene beziehungsweise vertrauenswürdige Dumps und ELF-Dateien öffnen; diese Entwicklerwerkzeuge sind keine Sandbox. Maximal 2 MiB Dump / 512 MiB ELF. **Abbrechen** beendet nur den eigenen Auswerteprozess samt Kindern. Zeitlimit: 180 Sekunden.

Jede Auswertung erhält einen eigenen markierten Temp-Ordner. Der überwachende Prozess wartet auf das Ende von Decoder und Debugger und räumt danach auf, auch nach Fehler, Abbruch oder Zeitlimit. Kurzzeitige Windows-Dateisperren werden mit begrenzten Wiederholungen behandelt. Vor jedem Löschversuch werden der absolute Zielpfad und die Zuordnung zum eigenen Arbeitsordner geprüft; fremde Ordner und Eingabedateien werden nicht gelöscht.

**Datenschutz:** Dumps und Berichte können Passwörter oder andere Speicherinhalte enthalten. Nicht ungeprüft veröffentlichen. Eingabedateien werden nicht geändert. Bleibt ein Ordner trotz Prozessende und Wiederholungen durch externe Software dauerhaft gesperrt, meldet das Tool den verbleibenden Pfad. Ein hartes Beenden des gesamten Tools, ein Betriebssystemabsturz oder Stromverlust kann die Bereinigung ebenfalls verhindern.
