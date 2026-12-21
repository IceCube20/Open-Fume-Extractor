# OFE-Bus und lokale Schnittstellen

[Handbuch](README.md) | [English](../en/bus.md)

Gilt für die [aktuelle Firmwarematrix](versions.md).
## Physischer OFE-Bus
250000 Baud, 8N1, Halbduplex-RS485 mit automatischer Richtungsumschaltung der vorgesehenen Wandler. Eine MCU, mehrere adressierte Knoten, gemeinsame Signalmasse, Linie statt großer Sternstruktur und 120 Ohm nur an den zwei physischen Enden.
GPIO-TTL, RS485 A/B, echte RS232 und USB sind unterschiedliche elektrische Schnittstellen. Jeder Knoten braucht den passenden Wandler. Unterschiedliche A/B-Beschriftung verschiedener Hersteller anhand ihrer Unterlagen prüfen; nicht mit Kurzschlusstests raten.
## Identität und Suche
UID/Seriennummer, Modulart, Adresse und Fähigkeiten unterscheiden. Adressen können sich bei Vergabe ändern; die Seriennummer dient der Wiedererkennung. Doppelte Werksadressen durch die vorgesehene Adressvergabe auflösen, nicht mehrere unabhängige MCUs gleichzeitig suchen lassen.
Eine modulweise Direktanfrage etabliert den Verbindungsstatus. Broadcasts wie LED-Sync ersetzen keinen gelungenen initialen Kontakt. Geplante Wartung und Wiederverbindung werden getrennt von gewöhnlichen Poll-Ausfällen behandelt.
## Lokale Gerätebusse
| Modultyp | Lokale Standardverbindung |
| --- | --- |
| JBC FAE Bus | 250000 Baud, 8E1 |
| JBC USB | CP210x-USB, dahinter 500000 Baud, 8E1 |
| Weller | 1200 Baud, 8N1, passende Pegel |
| Universal RS232 | 9600 Baud, 8N1 vor Profilüberschreibung |
| Modbus RTU | 9600 Baud, 8N1 vor Profilüberschreibung, eigener RS485-Bus |
OFE-Abfrage und lokales Protokoll dürfen unterschiedliche Baudraten/Framing verwenden. Ein Fehler im lokalen Gerät macht nicht automatisch den OFE-Transport fehlerhaft.
## Grenzen und Diagnose
Feste Paketgrenzen und kurze Hintergrundaufgaben vermeiden unbeschränkte Arbeit im Steuerloop. WLAN-Displays verwenden einen authentifizierten Tunnel und begrenzte ausstehende Requests; Funklatenz ist nicht identisch mit RS485-Antwortzeit.
Normale Polls, Wartungs-/OTA-Requests, späte Antworten und physische Parserfehler separat auswerten. Bei schlechtem Bus erst Leitung, Terminierung, Masse, Versorgung und Wandler prüfen, nicht pauschal Timeouts erhöhen.
Ein Busfehlerzähler ist kein elektrischer Nachweis eines Kurzschlusses. Software kann keine unbekannten Transceivergrenzen garantieren.
Weiter: [Diagnose](diagnostics.md), [Hardware](hardware.md), [Entwicklerreferenz](reference.md).
