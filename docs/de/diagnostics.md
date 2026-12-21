# Alarme, Diagnose und Fehlersuche

[Handbuch](README.md) | [English](../en/diagnostics.md)

Gilt für die [aktuelle Firmwarematrix](versions.md).
## Zustände unterscheiden
| Anzeige | Einordnung |
| --- | --- |
| OFE-Modul offline | MCU erreicht den Busknoten nicht; Fehler |
| lokales Gerät getrennt | JBC/Weller/RS232/Modbus hinter dem Knoten fehlt |
| optionale lokale Warnung stumm | Rohstatus bleibt, optionale Warnanzeige unterdrückt |
| gewählter benötigter Ausgang getrennt | bleibt Fehler, auch bei stummer optionaler Warnung |
| fehlende Hauptauswahl | Warnung; Signalweg bewusst konfigurieren |
| Daten ungültig/veraltet | keine zuverlässige gesunde Rückmeldung |
Die MCU ist Alarmquelle für Web, Displays und Integrationen. Gelb bedeutet Warnung, Rot Fehler; Audio hat zusätzlich die Priorität kritischer Pflichtausgangsfehler.
## LEDs und Lokalisieren
OFE grün/weiß zeigt etablierten Kontakt, rot einen verlorenen Kontakt. Update ist blau/weiß, Energiesparen lila/weiß, Lokalisieren abwechselnd blau/weiß. EVT-Warn-/Fehlerzustände folgen der gemeinsamen Alarmpolitik. Genaue physische Möglichkeiten hängen vom Board ab; eine virtuelle Anzeige bedeutet keinen freien LED-GPIO.
OFE- und lokale Geräteverbindung sind nicht gleich. Das Abschalten optionaler Überwachung soll kein orangefarbenes Dauerblinken aus demselben stummgeschalteten Grund erzeugen; echte Fehler bleiben sichtbar.
## Busqualität lesen
Aktuellen Onlinezustand und aufeinanderfolgende Live-Misses zuerst prüfen. Historische Timeouts können aus absichtlichem Abziehen stammen. CRC/LEN/ESC-Parserfehler, Sequenzabweichungen, späte Antworten und lokale Gerätetimeouts unterscheiden.
Explizites Entfernen per Scan setzt die Adressdiagnose dieses Moduls zurück; normale Offline-/Online-Wechsel behalten Historie. Globale physische Parserzähler bleiben vom Entfernen einzelner Module unberührt.
OTA- und Neustart-Wartefehler werden getrennt von normalen Poll-Timeouts erfasst. Nach Update kann ein Wiederverbindungsfenster laufen. Roh-CRC/LEN/ESC-Fehler werden nicht deshalb verschwiegen.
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
Zielboard/Revision, Firmware, Laufzeit/Resetgrund, aktive Verbindung, reproduzierbare Schritte und zeitgleiche Logs von MCU und betroffenem Modul angeben. Stack-/Watchdogursachen ohne Paniclog oder Coredump nicht als bewiesen darstellen.
Keine absichtlichen Kurzschlüsse, Baudraten- oder Taktstressversuche an unbekannter Hardware als normalen Diagnoseablauf durchführen.
