# RS485 Lab Review - Basis V2.8.0, Korrekturen 2.8.3-Preview

## Korrigiert: UART-Fehler konnten als PASS durchgehen

Der Befund wurde mit dem urspruenglichen V2.8.0-Messkern reproduziert.
In 2.8.2-Preview verhindern erfasste FIFO-/Pufferfehler, FRAME/BREAK,
PARITY, TX-Fehler und volle UART-Ereignisqueues ein PASS.

MeasurementCore.inc.h enthaelt den gemeinsam getesteten echten Messkern.
Fehler beim Paket werden paketbezogen gewertet; spaete Fehler nach dem
letzten Paket machen die gesamte Baudstufe ungueltig. Die UARTs werden vor
dem letzten Queue-Lesen gegen neue RX-Interrupts gesperrt. CSV,
Grenzsuche, TTL-Referenz und beide Browserdiagnosen respektieren diese
ungueltigen Ergebnisse. Bestehende unueberwachte TTL-Referenzen werden
nicht uebernommen. HardwareSerial ohne Hardwarezaehler ist UNVERIFIED.

Die neuen Regressionstests decken alle genannten Fehlerarten, sauberen
Verkehr, einen erneuten sauberen Lauf nach Fehlern, automatische
Baudgrenzen, spaete Fehler ohne Paketfehler und die Referenzpruefung ab.

## Noch offen aus der urspruenglichen Pruefung

Nach dem Hardwaretest von 2.8.2 zeigte der ESP32 einen UART-Treiber-
Allokationsfehler. In 2.8.3 sind die zusaetzlichen Fehlerdaten kompakte Flags
statt drei weiterer 64-Bit-Zaehler pro Ergebnis. Das spart 23.520 Bytes bei
980 Ergebnissen. Die Queuegroesse ist paketabhaengig, und die Treiber werden
pro Testlauf nur einmal angelegt. Initialisierungsfehler werden mit dem
konkreten SDK-Schritt sowie Heap-/Blockgroesse angezeigt.

Eine nachgewiesene Frontend-Race beim Polling ist ebenfalls korrigiert:
Antworten aus einer Abfrage vor einem neuen Start duerfen diesen neuen
Test nicht als unvollstaendig beenden. Native Tests pruefen die einmalige
Treiberallokation; Browsertests decken die verspaetete Antwort ab.

Die Fehlerueberwachung beginnt erst nach abgeschlossener Konfiguration
beider UARTs. FRAME-, PARITY- und BREAK-Interrupts sind explizit aktiviert.
Referenzprofil 3 und Sitzungs-Schema 7 erzwingen eine neue Referenzmessung.

1. Nutzbytes/s ist die gemessene Zeit der Paketfunktion, keine lueckenlose
   Gesamtdatenrate des Testlaufs. Schedulerpausen und Gegenrichtung sind
   dabei nicht als gemeinsame Zeitbasis enthalten.
2. Stop kann bei 4096 Bytes mit 1000 us Byte-Pause weiterhin ueber vier
   Sekunden brauchen. Die bestehende Paketfunktion unterbricht einen
   laufenden Paketversand nicht mitten im Paket.
3. Die angeforderte Baudrate wird pro Ergebnis gespeichert. Die Ist-Baudrate
   steht nur in der letzten UART-Info. Ein 100-Bd-Feintest ist keine Garantie
   fuer 100 Bd reale Aufloesung oder eine exakte Transceivergrenze.
4. Eine eindeutige Messlauf-ID fuer konkurrierende Browser fehlt.
5. Bestehende Create-/Import-Endpunkte validieren JSON nur oberflaechlich;
   ein umfassendes Datenbankschema- und API-Hardening ist nicht enthalten.
6. Hardwarefehlererfassung ueber Ereignisqueues ist keine hardwarenahe
   Zertifizierung. Extremes Stoeraufkommen, physische Signale, Treiberverhalten
   und ein Langzeittest muessen an echten Transceivern geprueft werden.

## Integrierte Oberflaechen

Bearbeitbares Inventar mit stabilen internen IDs und kurzen Anzeige-IDs,
Chipmetadaten nach Reload, mobile Verdrahtungsplaene, OFE-aehnliche
Netzwerkseite, eigener passwortloser OTA-Reiter sowie Deutsch/Englisch und
Hell/Dunkel stammen aus dem UI-Vorabstand 2.8.1-Preview.

## Testgrenzen / Test Limits

Native tests use the actual measurement core and OTA handlers with mock
UART/flash implementations. Browser tests use simulated HTTP responses.
SDK checks and build checks do not replace physical UART, flash, OTA,
power-loss or endurance testing. No device has been flashed automatically.

This version fixes the known false-PASS defect, not every limitation of the
original measuring algorithm. See README.md for configuration and usage.

