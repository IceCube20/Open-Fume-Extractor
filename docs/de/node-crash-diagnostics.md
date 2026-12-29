# Reset-, Absturz- und Fehlerdiagnose

[Handbuch](README.md) | [English](../en/node-crash-diagnostics.md)

## Bedienung

Im MCU-Web-Reiter **CLI** die MCU selbst oder das gewünschte Modul/Display auswählen.
Die neuen Befehle funktionieren auch an der lokalen seriellen CLI:

| Befehl | Ausgabe |
| --- | --- |
| `resetinfo` | Letzter Resetgrund, aktuelle Firmware, UID, Laufzeit und RTC-Bootzähler |
| `faults` | Dekodierte aktuelle Fehler- und Verbindungszustände |
| `crash` | Zustand des Core-Dump-Speichers, Größe und verfügbare Absturzzusammenfassung |
| `crash download` | Im MCU-Browser den gesicherten Core Dump als Binärdatei herunterladen |

Der Button **Absturzbericht** startet denselben Download. **CLI-Protokoll** lädt dagegen den sichtbaren Konsolentext herunter. Bei Modulen mit älterer Firmware bleibt der Absturzbericht-Button deaktiviert; die bisherigen CLI-Abfragen bleiben nutzbar.

Für die anschließende Auswertung am Windows-PC gibt es den [OFE Crash Viewer](../../tools/crash-report-viewer/README.md): `Start-OFE-Crash-Viewer.cmd` doppelklicken, Dump und passende Firmware-ELF auswählen und einen lesbaren Bericht als Text oder JSON exportieren. Das Tool arbeitet lokal und lehnt eine nicht passende ELF vor der Quellcodezuordnung ab.

Die jeweilige MCU und die gewünschten Module/Displays auf den aktuellen Stand aktualisieren, per Release-Paket oder eigenem Build. Zugehörige Versionen:

| Ziel | Version |
| --- | --- |
| MCU-S3 / MCU-P4 / MCU-P4 PoE | 2.2.6RC, je nach Build mit Developer-Suffix |
| Fan/IO / Fan/IO Pro | 1.1.90RC / 1.1.85RC |
| JBC FAE / JBC USB | 1.1.79RC / 1.1.95RC |
| Weller / Universal RS232 / Modbus RTU | 1.1.93RC / 1.0.89beta / 1.0.76beta |
| Display QSPI / ST7796 | 1.4.64RC / 1.0.74RC |
| Display S3 RGB / P4 RGB | 1.4.94RC / 1.0.55RC |

## Was gespeichert wird

Der ESP-Panic-Handler kann beim Absturz einen Core Dump in seiner vorhandenen Flash-Partition sichern. Das ist **kein Mitschnitt des gesamten UART-Logs**. Normalbetrieb, ROM-Startmeldungen oder nicht gespeicherte frühere Abstürze lassen sich dadurch nicht nachträglich rekonstruieren.

Beim Start prüft die Firmware den vorhandenen Dump einmal auf Größe und Integrität. Taskname, Programmadresse, gegebenenfalls Panic-Grund und auf Xtensa eine verfügbare Backtrace werden vorgehalten. Bei RISC-V erfolgt die eigentliche Stackauswertung am Rechner. Der angezeigte ELF-SHA-256-Wert kann abhängig vom SDK nur ein Präfix sein.

Ein vorhandener Bericht kann aus einer älteren Firmware stammen. Für eine zuverlässige Zuordnung zu Funktionsnamen/Quellzeilen die **ELF-Datei genau des abgestürzten Builds** aufbewahren. Nicht einfach die ELF des nächsten neu kompilierten Builds verwenden.

Unsere CLI löscht keinen Dump und verschiebt oder vergrößert keine Partition. Ein neuer Absturz kann den bisherigen Bericht überschreiben. Die geprüften vorhandenen Modul-Exporte reservieren Core-Dump-Speicher; die tatsächlich installierte Partitionstabelle und SDK-Konfiguration bleiben maßgeblich. Fehlende Partition, deaktivierter SDK-Support, leerer Speicher oder ungültiger Dump werden ausdrücklich gemeldet.

Stromausfälle, manche Watchdog-/Hardware-Resets oder ein Fehler beim Sichern erzeugen nicht zwingend einen gültigen Dump. Der RTC-Bootzähler ist ebenfalls **kein dauerhafter Lebenszeitzähler**; seine Erhaltung hängt von Reset und Versorgung ab.

## Übertragung und Grenzen

Die MCU liest ihren eigenen Bericht direkt. Bei einem Modul oder Display nutzt sie die bestehende authentifizierte CLI-Web-API und den OFE-Verbindungsweg, also auch gekoppelte WLAN-Displays. Je Abfrage werden höchstens 256 Dump-Bytes gelesen. Die Daten werden über begrenzte CLI-Seiten übertragen; zwischen Blöcken laufen normale Busaufgaben weiter.

Eine Boot-Sitzungskennung, Offset-/Größenprüfung sowie Block- und Gesamt-CRC32 verhindern, dass unvollständige, beschädigte oder aus verschiedenen Neustarts gemischte Daten als gültige Datei gespeichert werden. Das ist eine Integritätsprüfung, keine zusätzliche kryptografische Authentifizierung. Der Browser akzeptiert höchstens 1 MiB pro Dump.

Updates sperren die relevanten Lesewege. Im Browser abgebrochene Downloads speichern keine Teildatei; der Bericht im Gerät bleibt unangetastet. `crash read <Kennung> <Offset>` ist der interne, begrenzte Base64-Lesebefehl; auf einer lokalen seriellen CLI löst `crash download` keinen Browserdownload aus.

**Core Dumps können Zugangsdaten und andere Speicherinhalte enthalten.** Nur lokal speichern und vor dem Weitergeben prüfen. Die heruntergeladene `.bin` enthält die rohe ESP-Core-Dump-Datei einschließlich ihres Headers und wird mit dem passenden ELF und den [Espressif-Werkzeugen](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32/api-guides/core_dump.html) ausgewertet. Sie ist keine flashbare Firmware.

## Fehlerstatus richtig lesen

Module zeigen ihre tatsächlichen Rohbits; stummgeschaltete optionale Verbindungswarnungen können dort weiterhin sichtbar sein. `faults` verändert oder quittiert keine Fehler.

Bei JBC FAE wird die von der MCU bereitgestellte FAE-Fehlermaske gesondert bezeichnet. JBC USB zeigt Verbindung und Pending-Error-Flag, ohne daraus einen unbekannten Stationsfehler zu erfinden. Universal/Modbus unterscheiden lokale Busverbindung, Antwort-Timeouts, Prüfsummenfehler und Modbus-Exceptions.

Displays zeigen den lokalen MCU-Verbindungszustand und ihre bereits empfangenen MCU-Alarme. Fehlende Detailseiten oder bei getrennter MCU möglicherweise veraltete Daten werden gekennzeichnet. Die MCU zeigt ihre Alarmpolitik getrennt von den Modul-Rohbits. Das ist eine Momentaufnahme, keine Ereignishistorie.
