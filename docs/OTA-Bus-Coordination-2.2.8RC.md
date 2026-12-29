# OTA bus coordination: MCU 2.2.8RC

Superseded by [MCU-coordinated join windows in 2.2.9RC](Coordinated-Join-2.2.9RC.md):
cold boots now also wait for MCU invitations instead of sending autonomous JOINs.

## Deutsch

Vorbereiteter Quellstand, noch nicht als Firmware kompiliert oder auf Hardware
qualifiziert. Die veroeffentlichten Pakete werden nicht veraendert.

### Geplanter Wiederanlauf

- Alle elf Module/Displays starten nach `ESP_RST_SW` ohne unaufgeforderte
  RS485-Startanmeldungen. Das umfasst OTA und einen bewussten Software-Neustart.
  Die Busadresse bleibt gespeichert; ein Neustart ist kein neuer Busanschluss.
- Die MCU merkt das OTA-Ziel bereits vor Freigabe der Updatesitzung. Sie nimmt
  dieses bekannte Offline-Ziel bevorzugt per gerichteter `INFO`-Abfrage wieder
  auf, statt auf eine Startanmeldung oder die automatische Gesamtsuche zu warten.
- Die erste Sekunde bleibt dem verzoegerten Neustart vorbehalten. Danach gilt
  weiterhin maximal ein Offline-Probeversuch pro bestehendem 750-ms-Intervall.
  Normale Abfragen und Steuerung anderer Module laufen weiter.
- Die vorhandene `scanAddress()`-Sequenz liest INFO/CAPS und passende Statusdaten.
  Normale Timeout-Zaehler des Ziels beginnen weiterhin erst nach INFO plus
  validiertem Status oder spaetestens nach Ablauf der 15-s-Wiederanlaufphase.
- Nach echtem Einschalten und unerwarteten Resetarten bleiben die bisherigen
  Startanmeldungen erhalten. UID-ACK oder ein bereits empfangenes direktes
  MCU-Telegramm beendet weitere Startanmeldungen dieses Boots.
- Software-Neustarts ohne anwesende MCU bleiben still. Gerichtete Anfragen und
  angeforderte Discovery funktionieren trotzdem; eine neue MCU kann das Modul
  mit ihrer Startsuche oder einem manuellen Scan aufnehmen.
- Die WLAN-Sitzungsanmeldung der Displays ist davon unabhaengig und bleibt aktiv.

Es gibt keinen neuen Busbefehl, keinen persistenten OTA-Merker, keine neue
Heap-Allokation und keine globale Buspause. Dadurch gilt die stille Startregel
auch beim ersten Start einer neuen Firmware nach OTA aus einer aelteren Version.
Alte Modulfirmware behaelt jedoch ihr bisheriges Sendeverhalten bis zum Update.

### Verspaetete Scan-Antworten

Ein zweiter moeglicher Kollisionspfad war eine nach einer Verarbeitungspause
verspaetet gesendete Discovery-Antwort. Alle elf Knoten merken jetzt den Zeitpunkt
der lokalen Einplanung und verwerfen diese Antwort nach mehr als 420 ms. Das
liegt innerhalb des vorhandenen 450-ms-Empfangsfensters der MCU und entspricht
der bereits vorhandenen UID-Antwortfrist. Waehrend eines Firmwareupdates werden
eingeplante Discovery-Antworten ebenfalls verworfen. Die Zeitmessung erkennt keine
Bytes, die schon vor der Dekodierung lange im UART-Puffer lagen.

### Weitere Kollisionsmoeglichkeiten

- Kaltstart/Hotplug: Unaufgeforderte Erstanmeldungen sind ausserhalb des geplanten
  OTA-Neustarts weiterhin moeglich. Ein UID-abhaengiger Abstand ist keine
  garantierte Bus-Arbitrierung.
- Discovery: Mehrere Teilnehmer koennen im selben Suchslot antworten. Die
  bestehende begrenzte UID-Praefixsuche trennt solche Gruppen; die MCU reserviert
  Empfangsfenster auch vor physischem Fallback einer WLAN-Sendung.
- Doppelte Adressen oder mehrere MCUs am selben RS485-Bus koennen weiterhin
  gleichzeitige Sender verursachen. Die Topologie verlangt genau eine aktive MCU.
- Eine sehr spaete regulaere Antwort nach MCU-Timeout kann auf den Folgeauftrag
  treffen. Es wurde hier kein konkreter weiterer Fehler in einem solchen Handler
  nachgewiesen; Antwortzeiten und UART-Puffer bleiben im Hardwaretest zu pruefen.
- Auto-DE/RE-Nachlauf, Verdrahtung, Versorgung und Terminierung koennen ebenfalls
  beschaedigte Frames verursachen. LEN/CRC-Zaehler allein beweisen keine Kollision.

Normale Timeout-, LEN-, CRC- und Zuordnungsfehler werden nicht ausgeblendet.

### Vorbereitete Versionen

| Ziel | Version |
| --- | --- |
| MCU-S3 / MCU-P4 PRE-V3 / MCU-P4 PoE | 2.2.8RC |
| Fan/IO | 1.1.92RC |
| Fan/IO Pro | 1.1.87RC |
| JBC FAE Bus | 1.1.81RC |
| JBC USB | 1.1.96RC |
| Weller Zero Smog Bus | 1.1.95RC |
| Universal RS232 | 1.0.90beta |
| Modbus RTU | 1.0.77beta |
| Display QSPI 320x480 | 1.4.65RC |
| Display ST7796 320x480 | 1.0.75RC |
| Display S3 RGB 800x480 | 1.4.95RC |
| Display P4 800x480 | 1.0.56RC |

Fuer den konkreten Test zuerst die verwendete MCU und Fan/IO Pro bauen und
aktualisieren. Danach noch einmal Fan/IO Pro per Modul-OTA aktualisieren und die
Zaehlerdifferenzen aller anderen Module vergleichen. Alle weiteren Knoten werden
fuer die gleiche Start-/Scan-Politik ebenfalls neu gebaut. Kein Loeschen der
Einstellungen erforderlich. Alte Diagnosezaehler verschwinden nicht rueckwirkend.

## English

Prepared source only; firmware compilation, flashing and hardware testing remain
with the owner. Versions are listed above; published artifacts are unchanged.

All eleven nodes suppress unsolicited physical boot JOINs after `ESP_RST_SW`
(OTA or a deliberate software restart). Their address remains known, and all
solicited requests/discovery continue working. The MCU prioritizes its remembered
OTA target for directed INFO/CAPS/status adoption, after the existing one-second
settling period and within the existing single-probe/750-ms budget. Other node
control/polling is not paused. Recovery timeout accounting still requires valid
INFO plus status, with a 15-second hard limit. Display WiFi session establishment
is independent and unchanged.

Cold/unexpected boots retain announcements, cancelled after UID ACK or addressed
MCU contact. A software-restarted node without an MCU remains discoverable by
startup/manual scans. No new protocol, persistent marker or heap allocation is
needed, including for the first OTA transition from old firmware. Old running
node firmware retains its original behaviour until updated.

Deferred discovery replies are dropped more than 420 ms after local scheduling
or during OTA, within the MCU's 450-ms window. This does not measure bytes waiting
in the UART before decoding. Residual risks include cold-plug announcements,
discovery slot collisions (handled by existing bounded UID prefix splitting),
duplicate addresses, multiple active MCUs, very late ordinary replies and physical
Auto-DE/RE/wiring/power/termination problems. A damaged-frame header is evidence
to investigate, not proof of an electrical collision. Normal errors are not hidden.

## Checks

`python tools/tests/join_pacing_native/run.py` exercises production boot policies,
announcement/deferred-reply functions and identical helper copies for all eleven
targets. Tests cover quiet software resets, preserved cold/fault resets, solicited
discovery after quiet boot, MCU-contact cancellation, retry spacing/budget,
expiry boundaries, active-update cancellation and unsigned timer wrap.

`python tools/tests/bus_diag_lifecycle_native/run.py` exercises the actual offline
probe method on all three MCU profiles: OTA priority, settling, one-probe budget,
normal peer progress and wraparound, alongside existing INFO/status/accounting
tests. Parser/request-window tests cover strict rejection, physical send guards,
reserved discovery windows and mixed RS485/WiFi response ownership. Host tests
do not establish electrical reliability or replace full firmware builds.
