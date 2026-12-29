# Module boot announcement pacing

Follow-up: [coordinated restart policy for MCU 2.2.8RC](OTA-Bus-Coordination-2.2.8RC.md).
The spacing fix below does not by itself prevent an individual JOIN from colliding.

## Deutsch

Bei einem Fan/IO-Pro-Update mit MCU 2.2.7RC wurde am unbeteiligten JBC-USB-Modul
0x11 ein `GET_TELEMETRY`-Timeout erfasst. Im selben Wartefenster lagen fuenf
gueltige Anmeldetelegramme von 0x20 (`CMD 0xA3`, Sequenz 0) und ein verworfener
LEN-Frame vor: 113 empfangene Bytes statt der vom Header erwarteten 26 Bytes.
Das passt zu einer Kollision beim Wiederanmelden. Die Diagnose allein beweist
aber weder die genaue elektrische Ursache noch, welche Antwort beschaedigt wurde.

Im Code fehlte bei vier Modulen das erneute Setzen von `next_join_announce_ms`
nach einer Startanmeldung. Nach dem ersten Termin konnten die restlichen
Anmeldungen deshalb in unmittelbar folgenden Schleifendurchlaeufen gesendet
werden. Jetzt wird nach jeder Anmeldung die bereits vorhandene UID-/Runden-
abhaengige Wartezeit von 300 bis 1199 ms angewendet.

| Modul | Vorbereiteter Quellstand |
| --- | --- |
| Fan/IO | 1.1.91RC |
| Fan/IO Pro | 1.1.86RC |
| JBC FAE Bus | 1.1.80RC |
| Weller Zero Smog Bus | 1.1.94RC |

Die acht Anmeldeversuche und ihr Abbruch nach UID-Discovery-Bestaetigung bleiben
erhalten. Keine Aenderung an MCU, JBC USB, Universal, Modbus oder Displays fuer
diese Korrektur. Keine neuen Heap-Allokationen oder blockierenden Wartezeiten.
Die Wiederanlauf-Klassifizierung aus MCU 2.2.7RC bleibt unveraendert. Ein Timeout
eines anderen Moduls bleibt sichtbar und wird nicht als Updatefehler versteckt.

Fuer den konkreten Nachtest Fan/IO Pro neu bauen und aktualisieren, danach erneut
ein Modulupdate durchfuehren. Historische LEN-/Timeout-Zaehler werden nicht
geloescht: deren Zuwachs vor und nach dem Test vergleichen. Die Korrektur beseitigt
die Telegrammserie, garantiert aber keine kollisionsfreie RS485-Arbitrierung.

## English

An unrelated JBC USB node timed out waiting for telemetry during a Fan/IO Pro
restart. That receive window contained five discovery announcements from 0x20
and a rejected length frame (113 bytes received, 26 expected). This supports a
boot-announcement collision hypothesis but does not prove the electrical cause.

Fan/IO, Fan/IO Pro, JBC FAE and Weller failed to reschedule their boot announcements
after the first deadline. Each now uses the existing UID/round-dependent delay
of 300-1199 ms between attempts. Prepared versions are listed above. Retry limits,
UID-ACK cancellation and normal timeout accounting remain unchanged. Other node
firmwares and MCU source are unchanged by this fix; compilation, flashing and
hardware qualification remain with the owner. This fixes the burst, not all
possible collisions; compare counter deltas instead of existing history.

## Checks

Run `python tools/tests/join_pacing_native/run.py` on the existing MSVC host setup.
The harness extracts the production announcement and delay functions from all
eleven module/display sketches; only transmission and platform dependencies are
stubbed. Before the correction exactly the four affected nodes failed. Afterwards
all eleven pass: initial deadline, repeated-loop burst prevention, retry budget,
UID-ACK cancellation, unsigned timer rollover and display update suppression.
This is not an ESP firmware build or an electrical collision test.
