# Module und angeschlossene Geräte

[Handbuch](README.md) | [English](../en/modules.md)

Gilt für die [aktuelle Firmwarematrix](versions.md).
## Gemeinsamer Ablauf
Passende Firmware installieren, Modul am OFE-Bus suchen, eindeutige Adresse/Seriennummer und Alias prüfen, danach lokalen Geräteanschluss oder Hardwareprofil einrichten. Einstellungen speichern und nach einem Neustart zurücklesen. OTA verwendet die normale signierte Datei für genau dieses Ziel.
| Adressfamilie | Geräte |
| --- | --- |
| `0x10..0x1F` | JBC FAE Bus und JBC USB |
| `0x20..0x2F` | Fan/IO und Fan/IO Pro |
| `0x30..0x3F` | Weller Zero Smog |
| `0x40..0x4F` | alle Displayvarianten |
| `0x50..0x5F` | Universal RS232 |
| `0x60..0x6F` | Modbus RTU |
Die Adressen sind Familienbereiche, keine Zusicherung, dass die MCU alle Bereiche gleichzeitig vollständig belegen kann. Gesamtkapazität: 16 Module auf S3, 32 auf P4.
## JBC FAE Bus
Überwacht den kompatiblen Stationsanschluss und liefert Work/Stand. Nach erfolgreicher Verbindung bleibt Stand sinnvoll auswertbar, wenn Work aus ist. Anschluss ist eine lokale Verbindung, nicht der OFE-Bus.
Stationskennung, Adresse und Verbindungsflags prüfen. Die emulierte FAE-Variante ist für einen Absaugplatz ausgelegt. Geräte-IDs werden separat zur Firmwarekennung behandelt und sind keine universellen konstanten IDs aller Originalgeräte. Keine unbekannten IDs von anderen Installationen kopieren.
Toolentnahme, Rückstellen, Nachlauf, erneuten Work während Nachlauf und Trennen der Station prüfen.
## JBC USB
ESP32-S3 als Host für unterstützte JBC-Stationen mit CP210x-Adapter; geschützte 5-V-VBUS-Versorgung erforderlich. Portzahl, Stationsklasse, Zustände, Zähler und verfügbare Einstellungen werden aus der erkannten Station bestimmt. Nicht jede Station unterstützt jeden Wert oder Schreibbefehl.
Nach Stationswechsel verschwinden nicht unterstützte Bedienelemente nach der Descriptor-Abstimmung. Serviceabfragen dienen gezielten zusätzlichen Leseabfragen; leere/nicht unterstützte Werte nicht erfinden. Peripherieanzeigen sind Stationsmeldungen, keine automatische Zusicherung, dass ein OFE-Ausgang vorhanden ist.
## Weller Zero Smog
Passenden RS232-Pegelwandler verwenden. Lokale Verbindung arbeitet mit 1200 Baud. Lüfterfreigabe, Leistung, RPM, Licht und Filterdaten sind abhängig vom unterstützten Gerät.
Filterintervall Aus deaktiviert den programmierten Timer und setzt dessen Betriebszeitzähler zurück. Filterbetriebszeit zurücksetzen nach Filterwechsel verwenden, wenn das Intervall erhalten bleiben soll. Filterzustand und zeitbasierter Zähler sind unterschiedliche Informationen.
Während Trennung können letzte Messwerte stehen bleiben; sie sind keine frischen Daten. Optionale Verbindungswarnungen lassen sich stummschalten. Ist das Modul benötigter Ausgang, bleibt die getrennte Geräteverbindung ein Fehler.
## Fan/IO und Fan/IO Pro
GPIO-Hardware-Editor für Hauptlüfter, native Ein-/Ausgänge, Aliase und LED-Kanäle verwenden. Pro bietet zusätzlich Drucksensor-/Filterfunktionen. Der Editor arbeitet mit einem Entwurf; erst die bestätigte Konfiguration wird im Modul übernommen. Siehe [Fan/IO](fan-io.md).
## Universal RS232
Profil beschreibt UART, Anfrage/Antwort, Prüfsumme, Umrechnung und bis zu 32 Entitäten. RS232-Spannungspegel niemals direkt an GPIO anschließen. Mit bekanntem Gerät zunächst lokale Antworten nachweisen, dann Rollen zuweisen. Siehe [Profile](profiles.md).
## Modbus RTU
Lokaler Modbus-Master mit eigenem RS485-Wandler, getrennt vom OFE-Bus. Slaveadresse, Funktion, Register, Skalierung und Schreibrechte aus der Gerätedokumentation übernehmen. Registeradressen im Protokoll sind nullbasiert; eine Handbuchnummer wie 40001 ist nicht automatisch der gesendete Wert.
Ein nicht angeschlossenes Gerät erzeugt lokalen Verbindungsstatus, nicht allein deshalb wiederholte Antwort-Timeouts. Letztere sind eine gesonderte Diagnose einer etablierten antwortenden Verbindung.
## Abnahme und Störungen
OFE-online und lokales Gerät verbunden getrennt prüfen. Ausgänge zunächst ungefährlich testen. Polarität, Start/Stopp, Rückmeldung, RPM, Filterzustände, Kommunikationsausfall, Wiederkehr und Persistenz prüfen. Warnungen gelb, Fehler rot; Abschalten optionaler Überwachung löscht keine echten Hardware- oder Pflichtausgangsfehler.
Weiter: [Hardware](hardware.md), [Bus](bus.md), [Diagnose](diagnostics.md), [Updates](updates.md).
