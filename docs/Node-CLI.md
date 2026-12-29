# Node CLI / OFE bus CLI

## Deutsch

Aktueller Quellstand: **MCU 2.2.6RC** (S3, P4 PRE-V3, P4 PoE).
Alle sieben Busmodule und vier Displays haben eine lokale CLI und eine
seitenweise Bus-CLI. Einheitliche Hilfe mit Titel, Ziel und Befehl/Beschreibung.
Aktuelle Downloads stehen in der [Firmwarematrix](de/versions.md).

| Node | Neue CLI / einheitliche Hilfe ab |
| --- | --- |
| Fan/IO | 1.1.89RC (Bus-CLI bereits ab 1.1.88RC) |
| Fan/IO Pro | 1.1.84RC |
| JBC FAE Bus | 1.1.78RC |
| JBC USB | 1.1.94RC |
| Weller Zero Smog | 1.1.92RC |
| Universal RS232 | 1.0.88beta |
| Modbus RTU | 1.0.75beta |
| Display 320x480 | 1.4.62RC |
| Display 800x480 (S3 RGB) | 1.4.92RC |
| Display ST7796 320x480 | 1.0.72RC |
| Display P4 800x480 | 1.0.53RC |

### Bedienung

- **MCU-Weboberflaeche:** eigener Reiter **CLI**, direkt unter `/cli`.
  Ziel waehlen, Befehl eingeben, mit Enter oder Senden ausfuehren. MCU ist
  das lokale Ziel; Bus-Nodes werden mit Adresse und Namen aufgefuehrt.
  Offline-Nodes und nicht unterstuetzte Firmware bleiben sichtbar, sind aber
  nicht bedienbar. Node-Liste mit dem Aktualisieren-Symbol neu einlesen.
- **Serielle MCU-CLI:** `node 0x20 help`, `node 0x20 status`,
  `node 0x20 busdiag`. Die vorhandenen MCU-Befehle funktionieren weiterhin.
- **Direkt an jedem Node:** seriell mit **115200 Baud** bzw. dem bestehenden
  Display-USB-CDC-Port, z. B. `help` oder `status`. Auch ohne MCU bedienbar.
  CR/LF oder etwa 1,2 s Eingabepause. Lokaler Prompt und Detailausgaben koennen
  je nach Node abweichen; das Format der Hilfe ist gleich.

Gemeinsame Node-Befehle: `help`, `info`, `status`, `heap`, `tasks`,
`busdiag` (Alias `bus`), `reboot`, `reboot confirm`.
`reboot` allein zeigt nur den Bestaetigungshinweis. Fan/IO und Fan/IO Pro
bieten `io`; Fan/IO Pro, JBC FAE/USB, Weller, Universal und Modbus bieten
`local` fuer geschuetzte Schnittstellendaten. Ab MCU 2.2.5RC und den aktuellen
Displayversionen sind auch die erweiterten Displaybefehle ueber den lokalen
Parser erreichbar. Sie laufen ausserhalb des Bus-Tasks, mit begrenzten
Antwortsnapshots bis knapp 8 KiB. Je nach Display gibt es `render`, `perf`,
`tile`, `ppa`, `timerdiag` oder weitere Befehle; `help` ist massgeblich.
Details und Neustartverhalten: [Displaydiagnose](de/displays.md#rendering-und-diagnose).

Ab dem aktuellen Diagnose-Firmwarestand gibt es auf MCU, Modulen und Displays
`resetinfo`, `faults`, `crash` sowie im MCU-Browser `crash download`.
Versionen, Grenzen und Datenschutz: [Reset- und Absturzdiagnose](de/node-crash-diagnostics.md).
Neustart wird bei Firmwareupdates, aktivem Ausgang bzw. aktivem JBC-Work
abgewiesen; die Ausgaenge werden nicht zwangsweise abgeschaltet.
Der eigentliche Neustart erfolgt verzoegert nach der Antwort und mit erneuter
Pruefung. `tasks` und Stackreserven haengen vom Zieltyp ab; nicht jeder Node
liefert eine vollstaendige Taskliste. Buszaehler sind ein vom Bus-Worker
veroeffentlichter Snapshot.

Das MCU-Ziel im Web bietet dieselben Abfragen wie die lokale Konsole:
`help`, `info`, `status`, `modules`/`mods`, `module <Adresse>`/`mod <Adresse>`,
`heap`/`heap status`, `tasks`/`stack`, `log`, `routes`/`routing`,
`busdiag`/`bus`/`rs485`, `network`/`network status`/`wifi`/`wifi status`,
`mqtt` und `webcert`. Bei einem HTTP-Build meldet `webcert`, dass HTTPS
deaktiviert ist. Die Abfragen verwenden einen gemeinsamen Print-Formatierer;
auch lokale serielle Abfragen werden im Steuerloop vorbereitet und danach
ausserhalb des Steuerloops seriell ausgegeben. Die Statusseite hat ebenfalls
einen CLI-Navigationslink.

Schreibende MCU-Befehle wie Scan, Reset, Log-Umschaltung oder Dauer-Monitor
werden dadurch nicht in der Web-CLI freigeschaltet. Es gibt keine freie Shell und keine Weiterleitung
von Passwoertern, NVS-Inhalten, lokalen Geraetebefehlen oder laufenden Logs in
normalen Statusabfragen. Ein explizit heruntergeladener Core Dump kann jedoch
vertrauliche Speicherinhalte enthalten und muss entsprechend geschuetzt werden.

Pfeil hoch/runter ruft die letzten 32 Eingaben im aktuellen Browserfenster ab.
Leeren betrifft nur die Anzeige; Herunterladen exportiert den angezeigten Text.
Das Terminal ist auf 65536 Zeichen begrenzt. **Abbrechen beendet nur das Abholen der
Antwort**, nicht bereits ausgefuehrte Befehle. Browser- und Bus-Sitzungen haben
kurze Zeitlimits. Kein automatischer Neuversuch nach einem Bus-Timeout;
BUSY-Antworten werden begrenzt erneut angefragt.

### Bus- und Sicherheitsgrenzen

Der HTTP-Zugriff nutzt den vorhandenen Login, Origin-/CSRF-Schutz und die
bisherige HTTP-/HTTPS-Buildauswahl. CLI-Busrequests werden ausschliesslich im
MCU-Steuerloop ueber die bestehende Command-Queue ausgefuehrt. Es gibt pro
Queue-Eintrag maximal eine Transaktion (40 ms bei Busmodulen, 120 ms bei
Displays, auch ueber die bestehende WLAN-Sitzung) und mindestens 25 ms Abstand
zwischen CLI-Busabrufen. OFF-/Sicherheitsbefehle behalten ihre Prioritaetsqueue.
Bei Scan oder Updates werden CLI-Busabrufe als beschaeftigt abgewiesen.
Ein absolut unveraendertes Echtzeitverhalten wird dadurch nicht garantiert;
Laufzeit und Buslast muessen am realen Aufbau getestet werden.

Jeder Node akzeptiert Bus-CLI nur als direkt adressierte Anfrage von `ADDR_MASTER`.
Die Diagnose verlaengert **nicht** den Ausgangs-Failsafe und setzt den
MCU-Verbindungsstatus nicht zurueck. Der Bus bleibt physisch vertrauensbasiert;
die Quelladresse ist keine kryptografische Authentifizierung.

Busmodule behalten einen Antwortsnapshot mit 1023 Textbytes; aktuelle Displays
haben bis zu 8191 Bytes. Befehle sind auf 63 ASCII-Zeichen begrenzt.
Der MCU-Snapshot hat bis zu 4095 Bytes auf S3 bzw. 8191 Bytes
auf P4; zu lange Ausgaben werden mit `[Output truncated]` gekennzeichnet.
MCU-Ausgaben unterstuetzen UTF-8 und werden nur an vollstaendigen Zeichengrenzen
geteilt. Der HTTP-Antwortwert `count` und der Offset zaehlen Bytes, nicht Zeichen.
Das Busformat bleibt kompatibel. Fan/IO 1.1.88RC bleibt bedienbar, braucht
aber fuer die neue Hilfe und den Reboot-Hinweis die oben genannte Version.
Eine weitere Sitzung wird bis zum vollstaendigen Abruf oder nach 10 s abgewiesen.
Nach einem neuen Auftrag kann eine alte Antwort nicht weitergelesen werden.
Eine Wiederholung der ersten Seite mit gleicher noch gespeicherter ID und
gleichem Befehl liefert den Snapshot, ohne den Befehl erneut auszufuehren.
Dies ist kein dauerhaftes oder unbegrenztes Replay-Archiv.

### Wire Format, Version 1

Reservierter Befehl **`0x62 NODE_CLI`**, Antwort **`0xE2`**, OFE-Nutzlast maximal
192 Bytes. Mehrbytewerte Little Endian. Normales Frame-SEQ/CRC bleibt erhalten.

- Anfrage: Version (1), Request-ID (4, ungleich 0), Textoffset (2), danach nur
  fuer Offset 0 der ASCII-Befehl (1..63, ohne NUL). Fortsetzungen sind genau 7 Bytes.
- Erfolg: Status OK (1), Version (1), Request-ID (4), Textoffset (2),
  Gesamtlaenge (2), danach bis zu 182 ASCII-Textbytes ohne NUL.
- Fehler: ein regulaeres OFE-Statusbyte, z. B. UNKNOWN_CMD, BAD_LEN, BAD_VALUE,
  BUSY oder NOT_SUPPORTED. Kein Shell-/ANSI-Steuerzeichenkanal.
- MCU prueft ID, Offset, Version, Laengen und Textzeichen. Zu alte Firmware
  wird je Modultyp und Displayvariante vor einem Buszugriff abgewiesen.

## English

Current source: **MCU 2.2.6RC**, for S3, P4 PRE-V3 and P4 PoE. All seven bus
modules and four displays provide local and paged bus CLI access. Help uses the
same title, target label and command/description columns everywhere.
Required node versions are listed in the table above. Fan/IO 1.1.88RC remains
wire-compatible; 1.1.89RC adds the uniform help and bare-reboot hint.
Current downloads are listed in the [firmware matrix](en/versions.md).

Use the MCU's **CLI** tab (`/cli`) to select MCU or a supported node. The MCU
serial console accepts `node 0x20 help`, `node 0x20 status`, etc. Every node has
direct serial access at 115200 baud or its existing display USB-CDC port, even
without an MCU. Common commands: `help`, `info`, `status`, `heap`, `tasks`,
`busdiag`/`bus`, `reboot`, `reboot confirm`. Bare `reboot` only prints a
confirmation hint. Fan/IO and Fan/IO Pro have `io`; Fan/IO Pro, JBC FAE/USB,
Weller, Universal and Modbus also expose `local` interface details. With MCU
2.2.5RC and current display firmware, remote commands also use the display's
local parser outside the bus task, with paged replies up to just under 8 KiB.
Available render, benchmark and timer commands depend on the target; see `help`
and [display diagnostics](en/displays.md#rendering-and-diagnostics).
The current diagnostic firmware also adds `resetinfo`, `faults`, `crash` and
web `crash download`; see [reset and crash diagnostics](en/node-crash-diagnostics.md).
Legacy remote display
bus counters describe physical RS485, not WiFi packets.
Reboot is refused during updates, active outputs or active JBC Work, then
rechecked before restart.
`tasks` reports the executing task, not a complete task enumeration. The MCU web
target shares the local query formatters: `help`, `info`, `status`, `modules`,
`module <address>`, `heap`, `tasks`, `log`, `routes`, `busdiag`, `network`, `mqtt`
and `webcert`, including the aliases listed above. HTTPS-disabled builds report
that state for `webcert`. Serial query replies are also prepared on the owner
loop, then printed outside it. The status-page header includes the CLI link.
MCU writes/resets, scan, log changes and continuous monitoring remain outside
the web CLI. Normal status queries expose no passwords, raw local-device writes
or log streams. Explicitly downloaded core dumps can contain private memory,
including credentials, and must be treated as confidential.

Offline and unsupported nodes are visible but disabled. Refresh updates the
node list. Arrow keys recall up to 32 commands in this page; clear only clears
the display, download exports the bounded 65536-character transcript. Cancel stops fetching
the reply; it does not undo commands already executed. No automatic bus-timeout
replay; BUSY retries are bounded.

The existing login, Origin and CSRF checks protect the HTTP endpoints. Bus work
uses the owner-loop command queue with one bounded transaction per page
(40 ms for bus modules, 120 ms for displays over RS485 or the existing WiFi
session), a 25-ms
CLI rate limit, and existing safety-command priority. CLI bus access is suspended
during scans/updates. This is not a guarantee of zero realtime impact: measure
on hardware. Bus requests do not refresh node output failsafe or MCU-presence
state. Source-address checks are not cryptographic bus authentication.

The protocol above reserves `0x62`/`0xE2`, carries a nonzero request ID plus cursor,
limits commands to 63 ASCII bytes, module snapshots to 1023 text bytes and current
display snapshots to 8191 bytes, and never
broadcasts or streams logs. One session owns the bounded response until completion
or a 10-second expiry. Repeated first pages with the same retained ID/command
reuse the response, not execution; this is not unlimited replay protection.

Local MCU snapshots allow up to 4095 bytes on S3 and 8191 bytes on P4, with an
explicit truncation marker. Their UTF-8 pages end on character boundaries and the
HTTP `count`/offset fields count bytes, not JavaScript characters. The Fan/IO
wire format remains unchanged; existing 1.1.88RC nodes need no reflash for this.


MCU module tables use fixed-width type, alias, firmware, heap and miss columns.
UTF-8 aliases are clipped only at complete character boundaries. Per-type
firmware gates keep old nodes visible but disabled rather than probing unknown
commands. Display telemetry is sampled once per second; bus counters use a small
protected snapshot without changing render timing or the status-copy cadence.
