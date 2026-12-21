> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Seriennummernsuche / UID Discovery (MCU 2.1.74RC)

## Deutsch

Die bisherige automatische Broadcast-Suche kann zwei Module auf denselben der
64 Antwortplaetze legen. Mit den protokollierten IDs von JBC FAE und Universal
ergibt Runde 229 fuer beide 107 ms. Das ist ein reproduzierbares Kollisionsrisiko,
aber kein elektrischer Nachweis fuer jeden aufgezeichneten LEN-Fehler.

Die neue automatische Suche verwendet einen eigenen Befehl:

- Bekannte Module bleiben ueber die vorhandenen individuellen Busabfragen
  erreichbar. Die MCU schaltet ihre exakten Seriennummern nur fuer den aktuellen
  Suchlauf stumm. Ein neues Geraet an derselben Adresse wird nicht ausgeblendet.
- Neue Geraete werden nach einem Praefix ihrer 64-Bit-Seriennummer gefragt.
  Bei Parserfehlern wird die Gruppe schrittweise nach dem naechsten Bit geteilt.
  Nur CRC-gueltige, passende Antworten werden als Geraete uebernommen.
- Empfangene Seriennummern werden bestaetigt und antworten in diesem Suchlauf
  nicht erneut. Die Gruppe wird danach nochmals geprueft. Leere Gruppen werden
  mit einer anderen Runde wiederholt, um verlorene Antworten abzufangen.
- Zwischen automatischen Antwortfenstern bleiben mindestens 50 ms fuer normale
  Steuerung und Abfragen. Ausserhalb einer Suche gibt es keine zusaetzlichen
  regelmaessigen Suchabfragen pro Modul. Der bisherige Zwei-Minuten-Abstand wird
  ab Ende eines Suchlaufs gerechnet.
- Alte Modul-Firmware ignoriert den neuen Broadcast-Befehl. Ein anschliessender,
  schrittweiser INFO-Scan fehlender Adressen erhaelt ihre automatische Erkennung
  bei eindeutigen Busadressen. Der vollstaendige Modulscan behaelt die bisherigen
  acht Suchrunden fuer alte Geraete und doppelte Adressen.
- Ein vollstaendiger Scan sucht zuerst per UID. Bereits gefundene aktuelle
  Module bleiben im markierten Legacy-Rueckfall still. Eine alte MCU mit dem
  bisherigen ein Byte langen Suchauftrag bekommt weiterhin normale Antworten.

Die Suche ist iterativ: feste 65 Praefixeintraege, hoechstens 256 Abfragen und
maximal so viele Ergebnisse wie die jeweilige MCU Module unterstuetzt. Sie
allokiert keinen Heap, schreibt keine Konfiguration und startet keinen neuen
Task. Die Suchdaten liegen im Scheduler, nicht als grosser Task-Stack-Puffer.
Anhaltende Stoerungen fuehren zum begrenzten Abbruch mit serieller Meldung;
Teilergebnisse bleiben erhalten. Die naechste automatische Suche versucht es
erneut. Das ist keine Garantie gegen elektrische Stoerungen, identische UIDs,
verlorene Telegramme oder Kollisionen zwischen ausschliesslich alten Modulen.

Aktuelle Module verwerfen auf dem neuen Suchpfad Antworten, die mehr als 420 ms
nach dem Verarbeiten des Suchauftrags gesendet wuerden. Das ersetzt keine Messung
der UART-Empfangslatenz. Das reservierte MCU-Antwortfenster bleibt bei 450 ms.
Nicht passende Header und fehlerhafte CRC werden weiterhin strikt verworfen.

### Neu Kompilieren

| Firmware | Neuer Stand |
| --- | --- |
| MCU-S3 / MCU-P4 / MCU-P4 PoE | 2.1.74RC, lokale Builds mit Developer-Suffix |
| JBC FAE | 1.1.73RC |
| JBC USB | 1.1.89RC |
| Fan/IO | 1.1.83RC |
| Fan/IO Pro | 1.1.79RC |
| Weller | 1.1.87RC |
| Universal RS232 | 1.0.83beta |
| Modbus RTU | 1.0.70beta |
| Display RGB 800x480 | 1.4.63RC |
| Display QSPI 320x480 | 1.4.47RC |
| Display ST7796 320x480 | 1.0.57RC |
| Display P4 800x480 | 1.0.26RC |

Die MCU und die verkabelten Busmodule sollten aktualisiert werden, damit die
neue Suche genutzt wird. Reine WLAN-Displays nehmen an dieser physischen Suche
nicht teil. Gemischte Firmwarestaende bleiben ueber die Rueckfallwege nutzbar.
Die Suche flasht oder veroeffentlicht selbst keine Firmware. Die gemeinsame
Veroeffentlichung wird in den [Release-Hinweisen zu 2.1.76RC](RELEASE-2.1.76RC.md)
beschrieben. Im gemeldeten PoE-Hardwarelauf sind die zuvor beobachteten CRC-/LEN-
Fehler bisher nicht wieder aufgetreten. Das ersetzt keine Langzeitabnahme aller
Boards. Nach dem Update mindestens einen passiven Fuenf-Minuten-Test ohne
Modulscan und einen separaten Erkennungstest mit neuen/doppelt adressierten
Modulen machen.

## English

The legacy discovery hash maps serial numbers to only 64 reply slots. Different
UIDs can select the same slot. The new physical-only command, `0x26`, adds
search-session acknowledgements and a bounded, iterative LSB-first UID-prefix
walk. Known identities are acknowledged before automatic discovery; their
ordinary individual polling continues. Address equality alone never suppresses
an unknown identity.

Version 1 payloads use little-endian integers:

| Operation | Payload |
| --- | --- |
| Acknowledge one UID | `version=1, mode=0, session:uint32, uid:uint64` (14 bytes) |
| Query a prefix | `version=1, mode=1, session:uint32, bits:uint8, prefix:uint64, round:uint8` (16 bytes) |
| Reply (`0xA6`) | Existing 18-byte discovery payload, matching sequence |
| Legacy fallback (`0x23`) | `round, marker=0xD6, session:uint32` (6 bytes) |

Session zero, non-canonical prefixes, depths above 64 and malformed requests are
ignored. Acknowledgements are consumed by opted-in physical peripheral links.
The existing deferred discovery handlers build replies, preserving module OTA
guards and payload layout. New replies use `0xA6` with a freshly calculated CRC;
they do not get routed over WiFi. Successful acknowledgement also ends remaining
boot announcements. No serial-number acknowledgement is persisted.

The MCU accepts only CRC-validated physical replies matching its active query,
sequence, UID prefix and response address. Parser errors subdivide the group;
successful identities are acknowledged before another probe. Quiet groups get
two attempts. Storage is fixed (65 prefixes plus the MCU's module capacity),
and the search stops after 256 queries. Noise can still cause partial results;
this is not electrical collision detection or a proof that every device exists
in a finished result. Legacy-only duplicate-address discovery remains bounded
and probabilistic.

The two-minute automatic cycle uses cooperative steps with a 50 ms gap between
450 ms reply windows. Missing-address INFO probes cover older modules without
periodically making all known modules broadcast replies. A full scan first
collects updated modules and then runs legacy rounds for older devices. Updated,
acknowledged modules skip the marked fallback for that session; ordinary legacy
one-byte discovery requests still work, including after an MCU replacement.

Native tests compile the real Link/parser, search engine, coordinator methods
and discovery reply builders from all module families. Coverage includes the
recorded 107 ms FAE/Universal slot collision, prefix splitting, full 64-bit UIDs,
32 simulated devices, malformed packets, exact-UID suppression, sessions,
legacy requests, routing filters, response expiry, clock wrap and noisy-bus
budgets. The collision replay simulates an overlap; it is not a hardware test.
