# RS485 Lab - OFE Transceiver Tester

Standalone ESP32 firmware / eigenstaendige ESP32-Firmware.
Version: **2.8.3-Preview**. This is a lab tool, not an OFE bus node.

## Deutsch

Der Tester ist jetzt Teil des OFE-Projekts. Sketch:
[RS485_Tester_V280.ino](RS485_Tester_V280/RS485_Tester_V280.ino).
Der Ordner-/Sketchname bleibt fuer Arduino und die OTA-Anwendungskennung
unveraendert; die Firmware meldet 2.8.3-Preview.

Fertige Bin-Exporte und Build-Angaben: [firmware/ESP32](firmware/ESP32/).
Der vollstaendige Build fuer esp32:esp32:esp32 mit Arduino-ESP32 3.3.12
ist bestanden und passt in den Standard-OTA-Slot. Nicht geflasht.

### Verdrahtung

| Anschluss | TX | RX |
| --- | --- | --- |
| UART1 | GPIO26 | GPIO25 |
| UART2 | GPIO17 | GPIO16 |

Ein ESP32 bedient beide Transceiver. Gemeinsame Masse, passende Versorgung
und 3,3-V-vertraegliche UART-Pegel beachten. Der Assistent zeigt die logische
Verdrahtung; sie ist keine physische Steckeransicht eines bestimmten Moduls.

**Nur an einem isolierten Messaufbau testen. Nicht mit einem laufenden
OFE-Bus oder anderen aktiven Busmastern verbinden.**

### Korrigierter Messkern

- UART FIFO_OVF, BUFFER_FULL, FRAME/BREAK und PARITY verhindern PASS.
- Teilweise fehlgeschlagenes Schreiben oder TX-Ende mit Fehler verhindern PASS.
- Volle UART-Ereignisqueues machen eine Messung ungueltig: verlorene
  Fehlerereignisse koennen dann nicht ausgeschlossen werden.
- Die Ereignisqueue hat passend zur Paketgroesse 128 bis 384 Eintraege.
  Kompakte Fehlerflags sparen im maximalen Auto-Test 23.520 Bytes gegenueber
  2.8.2. Die UART-Treiber werden nur einmal pro Lauf angelegt und zwischen
  Baudstufen wiederverwendet, um wiederholte grosse Allokationen zu vermeiden.
  Initialisierungsfehler zeigen UART, SDK-Aufruf, Fehlercode, freien Heap und
  groessten freien Block statt nur einer allgemeinen Fehlermeldung.
- Beide UARTs werden zuerst eingerichtet, danach FIFO und Setup-Ereignisse
  geleert und erst dann die Messfehlerueberwachung eingeschaltet. Ueberwacht
  werden Fehler im eigentlichen Messfenster, nicht Umschalttransienten.
- Fehler zwischen Paketen bzw. beim Abschluss werden erfasst. Wenn die
  Zuordnung zu einem Paket nicht moeglich ist, wird die ganze Stufe ungueltig.
- CSV, adaptive Grenzsuche, Assistent und Experten-Diagnose werten denselben
  Fehlerstatus aus. Eine FAIL-Zeile kann bei einem spaeten Stufenfehler
  weiterhin null paketbezogene Fehler enthalten; Paketanzahlen werden nicht
  kuenstlich erhoeht.
- HardwareSerial ohne UART-Ereignisueberwachung meldet UNVERIFIED, niemals PASS.
  Fuer mit Hardwarefehlerzaehlern ueberwachte PASS-Ergebnisse den nativen ESP-IDF-Modus verwenden.
  Auch PASS ist keine elektrische Zulassung oder allgemeine Baudratengarantie.
- Verspaetete Poll-Antworten vom vorherigen Start werden ignoriert. Der
  Assistent zeigt einen echten Treiberfehler direkt an.
- Alte TTL-Referenzen und alte laufende Assistentensitzungen werden nicht
  wiederverwendet. TTL-Referenz und Diagnose nach dem Update neu durchfuehren.
  Inventarmodule und historische Messdaten bleiben gespeichert; alte
  Messdaten werden dadurch nicht nachtraeglich validiert.

### Bedienung und Installation

Diagnose-Assistent, Expertenmodus, Messdatenbank, bearbeitbares Inventar
mit kurzen Anzeige-IDs, Netzwerk/System und eigener Update-Reiter.
Deutsch/Englisch und Hell/Dunkel sind enthalten.

Den gleichnamigen Sketchordner mit allen Headern oeffnen. Das passende
klassische ESP32-Boardprofil und ein Partitionsschema mit OTA und LittleFS
verwenden. Vor Aenderungen am Partitionsschema Daten sichern; solche
Aenderungen benoetigen eine USB-Installation.

Browser-Updates nutzen nur die normale Anwendungs-.bin. Keine merged.bin,
keinen Bootloader und keine Partitionstabelle im Update-Reiter hochladen.
Es gibt absichtlich kein Update-Passwort. Nur im vertrauenswuerdigen LAN
betreiben und keine Portfreigabe einrichten.

### Tests und Grenzen

Tests befinden sich unter [tests](tests/). Sie pruefen den echten Messkern
mit simulierten UARTs, die echten OTA-Handler mit simuliertem Flash und die
Browseransichten mit simulierten API-Antworten. Der SDK-Syntaxtest verwendet
die installierte Arduino-ESP32-Umgebung.

- Windows/MSVC: tests/check-core.ps1 und tests/check-ota.ps1.
- Python + Arduino CLI: tests/check-sdk.py.
- Node + Playwright: tests/check-ui.cjs; OFE_BROWSER_EXECUTABLE kann einen
  Chromium/Chrome-Pfad angeben. RS485_REVIEW_LANGUAGE=en testet Englisch.

Offen bleiben insbesondere die genaue Gesamtdatenratenanzeige, Stop-Latenz
bei grossen Byte-Pausen, die Speicherung der Ist-Baudrate pro Ergebnis und
eine eindeutige Run-ID fuer gleichzeitig geoeffnete Browser.
Siehe [REVIEW.md](REVIEW.md). Kein echter Transceiver-/Dauertest ersetzt
sich durch Softwaretests.

## English

The tester is included as a standalone tool in the OFE project. Open
[RS485_Tester_V280.ino](RS485_Tester_V280/RS485_Tester_V280.ino) with all
headers. Keep the sketch name unchanged for Arduino and OTA app identity.
Use the matching classic ESP32 profile with OTA app slots and LittleFS.

UART1 uses GPIO26 TX / GPIO25 RX; UART2 uses GPIO17 TX / GPIO16 RX.
Use a shared ground and ESP32-safe 3.3 V UART logic. Test only on an isolated
bench, never on a running OFE bus or alongside another active master.

The corrected core rejects FIFO/buffer overflows, framing/break/parity
errors, TX failures and full event queues. Late unassignable errors reject
the whole baud stage. CSV, automatic limits and both browser diagnostics
respect FAIL even when no individual packet error could be assigned.
HardwareSerial without hardware event monitoring reports UNVERIFIED.

Version 2.8.3 reduces the maximum auto-result allocation by 23,520 bytes,
sizes event queues for the packet size and reuses both UART drivers across
baud stages. RX monitoring starts after both UARTs have been configured and
setup transients cleared. The wizard ignores stale polling responses and
shows the real initialization error, including heap and largest block.

Old TTL references and old wizard sessions are not trusted. Run the
reference test again. Inventory and historic measurements are preserved;
old records are not retroactively validated.

The separate Update tab intentionally has no password. Use only a trusted
local network. Upload the normal application .bin, not a merged image,
bootloader, filesystem image or partition table. Partition changes require
USB installation and backups.

Tests cover the actual measurement and OTA handlers using simulated
hardware plus mobile/desktop browser scenarios. Remaining limitations are
listed in REVIEW.md; software tests do not certify physical transceivers.

