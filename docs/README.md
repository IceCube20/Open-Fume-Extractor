# Dokumentation

Benutzerhandbuch fuer MCU 2.1.82RC und die zugehoerigen Modul-Firmwares.
Die deutschen Einstiegsanleitungen enthalten Einrichtung, Bedienung und Updates;
die vertiefenden Funktionsreferenzen sind teilweise auf Englisch.

| Dokument | Inhalt |
|---|---|
| [Projektgalerie / Project Gallery](PROJECT-GALLERY.md) | Ansichten aus der MCU-Weboberflaeche, dem Logikdesigner und Home Assistant |
| [Projektweite Laufzeitpruefung (English, 2026-12-10)](Project-Runtime-Audit-2026-12-10.md) | OTA-Laengen, Display-Paketgrenzen, begrenzter UART-Empfang und sichere Einstellungsuebernahme |
| [Task Status Snapshots 2.1.85RC](Task-Status-Snapshots-2.1.85RC.md) | Getrennte MCU-Web/MQTT-Lesekopien, Display-Statusmodelle, Speicherbedarf und Nebenlaeufigkeitstests |
| [Release 2.1.82RC / Release Notes](RELEASE-2.1.82RC.md) | Aktueller Stand, Migration und bekannte Grenzen auf Deutsch und Englisch |
| [P4-Audio / P4 Audio (Quellstand 2.1.78RC)](MCU-Audio-2.1.77RC.md) | Korrigierter Audiostart, elf Klangmuster, Lautstaerke, Hardwarepins und noch erforderlicher Hardwaretest |
| [Eigene Sounds und Gong / Custom Sounds and Gong (2.1.79RC)](MCU-Audio-Import-2.1.79RC.md) | Browser-/USB-/SD-Import, vier dauerhafte Soundplaetze, Dateigrenzen und Fehlerschutz |
| [OFE Sound-Editor](../tools/sound-editor/README.md) | Lokales Browser-Tool fuer eigene Tonfolgen mit Vorschau, Projektdateien und MCU-kompatiblem WAV-Export |
| [Verbindungsueberwachung und EVT / Connection Monitoring and EVT (2.1.80RC)](Connection-Monitor-EVT-2.1.80RC.md) | Offline-Haken, physische/virtuelle LED-Unterdrueckung, erhaltene Statusdaten und Hauptausgangsschutz |
| [Module lokalisieren / Locate Modules (2.1.81RC)](Module-Locate-2.1.81RC.md) | Zielscheiben-Button, blau/weisses EVT-Blinken und Lokalisierungs-Popup auf allen Displays |
| [Modullisten-Bedienung / Module List Controls (2.1.82RC)](Module-List-Controls-2.1.82RC.md) | Erhaltener erster Klick, stabile Bedienelemente und Schutz vor veralteten Statusantworten |
| [UID-Erkennung / UID Discovery](UID-Discovery-2.1.74RC.md) | Seriennummernsuche, begrenzte Kollisionsaufloesung und Kompatibilitaet mit alten Modulen |
| [Diagnose und Energiesparen / Diagnostics and Eco](MCU-Diagnostics-Eco-2.1.76RC.md) | Lebensdauer der Modulzaehler, OTA-Wiederanlauf und Hintergrundscans ohne Eco-Aufwecken |
| [MQTT-TLS-Speicherzugriff (English)](MCU-MQTT-TLS-Ownership-2.1.72RC.md) | MQTT-Task besitzt den TLS-Client; Webabfragen lesen nur den zwischengespeicherten Status |
| [LEN-Aufzeichnung (English)](MCU-RS485-Length-Capture-2.1.73RC.md) | Begrenzter Mitschnitt fehlerhafter Frame-Laengen ohne Aufweichen der Parserpruefung |
| [MCU-Absturzdiagnose (English)](MCU-Crash-Diagnostics-2.1.69RC.md) | Separater Testbuild fuer Task-Stackreserven, sichere Kennungen und Heap-Integritaet; normal ausgeschaltet |
| [MQTT-Stackkorrektur (English)](MCU-MQTT-Stack-2.1.70RC.md) | MQTT-Stackfehler im Hardwarelog; JSON-Scratch in wiederverwendbarem PSRAM statt auf dem Taskstack |
| [USB-/SD-Geschwindigkeit (English)](USB-SD-Rate-2.1.68RC.md) | Gemessene Uebertragungsrate und vergleichbare Hardware-Messungen |
| [USB-/SD-Transfers (English)](USB-SD-Transfers-2.1.67RC.md) | Gebuendelte Uploads, groessere HTTP-Bloecke und sichere Rueckmeldungen beim Laufwerkswechsel |
| [USB / SD auf P4 (English)](SD-Storage-2.1.66RC.md) | SD-Karte als eigenes Laufwerk, Boardpins, sichere Auswahl und Hardware-Abnahme; HTTPS bleibt standardmaessig aus |
| [HTTPS-Transferreparatur (English)](MCU-HTTPS-2.1.65RC.md) | HTTP-Buildschalter, TLS-Speicherpolitik, parallele Browserabfragen und Transfer-Abnahmetests |
| [HTTPS-Statusabfragen vervollstaendigt (English)](MCU-HTTPS-2.1.64RC.md) | Logikuebersicht mit mehreren Definitionen, Deskriptoren und paralleler HA-Client im Regressionstest |
| [HTTPS-Browserabfragen (English)](MCU-HTTPS-2.1.63RC.md) | Koordinierte JSON-Abfragen, Browser-Verbindungswiederverwendung und noch ausstehender P4-CPU-Vergleich |
| [HTTPS-Startkorrektur (English)](MCU-HTTPS-2.1.62RC.md) | Korrigierte SDK-Abfrage fuer Session-Tickets, verschluesselter Start und USB-Wiederherstellung |
| [Persistentes HTTPS (English, Test zurueckgezogen)](MCU-HTTPS-2.1.61RC.md) | ESP-IDF-Server, wiederverwendete Verbindungen, HTTPS-CPU-Diagnose und Vergleichstest |
| [Optionales HTTPS und MQTT TLS (English)](MCU-HTTPS-2.1.60RC.md) | Buildschalter, private IPs, Zertifikatsvertrauen, HA-Pinning und Testgrenzen |
| [Security, Heap und Bus (English)](Security-Heap-Bus-2.1.59RC.md) | 2.1.59RC: Speichergrenzen, weniger Allokationen, CSRF, Bustests und HTTPS-Abwaegung |
| [Inbetriebnahme](Inbetriebnahme.md) | Aufbau, Erstflash, Einlernen und Abnahmetest |
| [Bedienung und Diagnose](Bedienung-Diagnose.md) | Statusseite, Alarme, LEDs, MQTT und Busdiagnose |
| [Hardware und Pinbelegung](Hardware-Pinbelegung.md) | GPIOs, Bus, Displays und Mechanik |
| [Firmware, Build und Updates](Firmware-Build-Update.md) | Arduino-Optionen, Bibliotheken, OTA und SDK-Sicherung |
| [Firmwarestände](Firmwarestaende.md) | automatisch erzeugte Versionsmatrix |
| [Weboberflaeche (English)](WEB-INTERFACE.md) | Hell/Dunkel, mobile Bedienung, Alarme und aktuelle Arbeitsablaeufe |
| [USB-Browser (English)](USB.md) | P4-Sticks, Ordner, Exportziele und Installation mit getrennter Bestaetigung |
| [LED-Ausgaenge (English)](FANIO_LED_OUTPUTS.md) | Fan/IO, Fan/IO Pro, GPIO-Konfiguration und erstes Anzeige-Beispiel |
| [Logikdesigner (English)](System-Automation.md) | Signale, Aktionen, Kapazitaet, Mehrfachauswahl und Leitungsfuehrung |
| [C6-Freigaben (English)](Hosted-C6-Catalog.md) | Boardgenaue Firmwarefreigaben, Tests und Wiederherstellung |
| [MCU-P4-PoE V3 (English)](MCU-P4-PoE-V3.md) | Hardwareprofil, Revisionen und Build |
| [Release 2.1.52RC (English)](RELEASE-2.1.52RC.md) | Aenderungen, Migration und Freigabehinweise |
| [Universal-/Modbus-Builder](Universal-Modbus-Builder.md) | Profilformat, Entities, Rollen und Testablauf |
| [WO-Befehlszustaende (English)](Write-Only-Command-Targets.md) | Sollzustand statt falschem Aus nach Neuladen; MCU 2.1.54 und Modulanforderungen |
| [Display Hybrid](Display-Hybrid.md) | RS485/WLAN/Bluetooth-Kopplung und Displayupdates |
| [Bluetooth Display Setup (English)](Display-Bluetooth-Pairing.md) | Direct MCU/display setup and forgetting a pairing |

Weitere technische Referenzen liegen direkt bei den betreffenden Modulen. Der
Einstieg in das gesamte Projekt befindet sich in der [Projekt-README](../README.md).

