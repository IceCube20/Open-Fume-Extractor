# Alarme, Diagnose und Fehlersuche

[Handbuch](README.md) | [English](../en/diagnostics.md)

Gilt für die [aktuelle Firmwarematrix](versions.md).
## Zustände unterscheiden
| Zustand | Tatsächliche Alarmierung |
| --- | --- |
| OFE-Modul offline | Eigener Fehler „Modul offline“, wenn ein bekannter Busknoten nicht mehr erreichbar ist |
| lokales Gerät getrennt | Modulspezifische Meldung, z. B. „JBC-Station getrennt“ oder „Weller-Verbindung getrennt“; bei optionalen Geräten nur bei eingeschalteter Verbindungsüberwachung |
| optionale lokale Warnung stumm | Einstellung, kein eigener Alarm: Rohstatus bleibt, optionale Verbindungswarnung entfällt |
| gewählter benötigter Ausgang getrennt | Geräteverbindungsfehler bleibt auch bei stummer optionaler Warnung erhalten; nicht erst bei laufendem Lüfter |
| fehlende/nicht verfügbare Hauptauswahl | Warnung für fehlenden beziehungsweise nicht verfügbaren Haupteingang/-ausgang |
| Daten ungültig/veraltet | Kein allgemeiner MCU-Alarm dieses Namens. Gültigkeit/Aktualität wird je Datentyp ausgewertet; unbekannte Daten sind nicht automatisch eine gesunde Rückmeldung |
Dies ist eine Zustandsübersicht, keine Liste wörtlicher Fehlermeldungen. Maßgeblich sind [Alarmbildung](../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/WebStatus.inc.h) und [Alarmpolitik](../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/ModuleAlarmPolicy.h).
Die MCU ist Alarmquelle für Web, Displays und Integrationen. Gelb bedeutet Warnung, Rot Fehler; Audio hat zusätzlich die Priorität kritischer Pflichtausgangsfehler.
## LEDs und Lokalisieren
OFE grün/weiß zeigt etablierten Kontakt, rot einen verlorenen Kontakt. Update ist blau/weiß, Energiesparen lila/weiß, Lokalisieren abwechselnd blau/weiß. EVT-Warn-/Fehlerzustände folgen der gemeinsamen Alarmpolitik. Genaue physische Möglichkeiten hängen vom Board ab; eine virtuelle Anzeige bedeutet keinen freien LED-GPIO.
OFE- und lokale Geräteverbindung sind nicht gleich. Das Abschalten optionaler Überwachung soll kein orangefarbenes Dauerblinken aus demselben stummgeschalteten Grund erzeugen; echte Fehler bleiben sichtbar.
## Busqualität lesen
Aktuellen Onlinezustand und aufeinanderfolgende Live-Misses zuerst prüfen. Historische Timeouts können aus absichtlichem Abziehen stammen. CRC/LEN/ESC-Parserfehler, Sequenzabweichungen, späte Antworten und lokale Gerätetimeouts unterscheiden.
Explizites Entfernen per Scan setzt die Adressdiagnose dieses Moduls zurück; normale Offline-/Online-Wechsel behalten Historie. Globale physische Parserzähler bleiben vom Entfernen einzelner Module unberührt.
OTA- und Neustart-Wartefehler werden getrennt von normalen Poll-Timeouts erfasst. Nach Update kann ein Wiederverbindungsfenster laufen. Roh-CRC/LEN/ESC-Fehler werden nicht deshalb verschwiegen.

Vorbereitete Anpassung ab MCU 2.2.7RC: Nach Modul-OTA beenden erst Geräteinfo und anschließende gültige Statusantwort das Wiederanlauffenster, weiterhin begrenzt auf 15 Sekunden. [Ablauf und Testhinweise](../Firmware-OTA-Recovery-2.2.7RC.md).
Ab 2.2.9RC: [Koordinierte Anmeldefenster](../Coordinated-Join-2.2.9RC.md) ersetzen spontane RS485-Startmeldungen. Während der Suchfenster können Anmeldungen untereinander kollidieren; die UID-Suche teilt diese Gruppen auf. Deshalb Parserfehler während Discovery von verlorenen normalen Antworten unterscheiden. Alte Teilnehmer müssen ebenfalls aktualisiert werden.
## Trace und Export
Passenden OFE- oder lokalen Trace wählen und kurze aussagekräftige Aufnahme erstellen. CSV/JSON liefern dekodierte Felder sowie Rohdaten, soweit das Protokoll bekannt ist. Exportziel am Browser oder P4 USB/SD wählen.
Vor Teilen IPs, Seriennummern, Zugangsdaten und identifizierende Gerätedaten prüfen. Ein MCU-Konfigurationsbackup ist kein geeigneter öffentlicher Diagnoseanhang.
## Typische Fälle
| Problem | Zuerst prüfen |
| --- | --- |
| Scan leer | Strom, GND, A/B-Polarität, Linie/Abschluss, Transceiver, nur eine MCU |
| OFE online, Gerät getrennt | separater lokaler Anschluss, Pegel, Baud/Parität, Slaveadresse |
| 0 RPM | Tacho-Pin, Impulszahl, reale Drehung, Anlaufzeit/Anforderung |
| Mindest-RPM-Fehler | konfigurierte Grenze gegen tatsächliche niedrigste Drehzahl |
| USB erkannt, nicht bereit | Konfiguration/MSC/Mount statt nur Geräteanzahl |
| WLAN-Display-Lates | Empfang, Aufnahmefenster, Transport-/Mutex-Diagnose statt pauschal größerer Timeout |
| fehlende Zeit | Route, DNS, NTP; IP allein reicht nicht |
| HTTPS-Ausfall | passender Build, `http://`/`https://`, Zertifikat, serieller Startlog |
`errno 12 / ENOMEM` beim Senden ist eine fehlgeschlagene Speicherbereitstellung im Sendepfad, nicht automatisch ein dauerhaft voller allgemeiner Heap.
## Geeigneter Fehlerbericht
Für `resetinfo`, `faults`, `crash` und den Core-Dump-Download über die MCU-CLI siehe [Reset- und Absturzdiagnose](node-crash-diagnostics.md). Das gilt für die MCU selbst sowie alle aktualisierten Module und Displays.

Zielboard/Revision, Firmware, Laufzeit/Resetgrund, aktive Verbindung, reproduzierbare Schritte und zeitgleiche Logs von MCU und betroffenem Modul angeben. Stack-/Watchdogursachen ohne Paniclog oder Coredump nicht als bewiesen darstellen.
Keine absichtlichen Kurzschlüsse, Baudraten- oder Taktstressversuche an unbekannter Hardware als normalen Diagnoseablauf durchführen.
