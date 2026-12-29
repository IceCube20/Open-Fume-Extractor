# MCU 2.2.7RC: OTA Recovery Handshake

## Deutsch

Vorbereiteter Quellstand für MCU-S3, MCU-P4 PRE-V3 und MCU-P4 PoE.
Firmware-Kompilierung, Flashen und Hardwaretest erfolgen durch den Besitzer.
Die veröffentlichte Version 2.2.6RC wird dadurch nicht verändert.

Nach einem erfolgreichen Modulupdate markiert die MCU das Ziel weiterhin als
im Wiederanlauf. Eine gültige Geräteinfo bestätigt jetzt nur seine Identität.
Normale Timeout-Zählung beginnt erst nach einer anschließend erfolgreich
validierten regulären Statusantwort. Die bestehende Mindestanlaufzeit von einer
Sekunde bleibt erhalten, damit Antworten vor einem verzögerten Neustart den
Wiederanlauf nicht vorschnell abschließen.

- JBC FAE/USB: akzeptierte `GET_STATE`-Antwort nach der jeweiligen Dekodierung.
- Fan/IO, Fan/IO Pro und andere Ausgangsmodule: gültige `GET_IO`- oder
  `GET_STATUS`-Antwort.
- Displays: akzeptierte `DISPLAY_STATUS`-Bestätigung, sowohl synchron über
  RS485 als auch asynchron über die bestehende WLAN-Sitzung.
- Eine Geräteinfo allein, Telemetrie, Cache-, Konfigurations- oder Fast-Poll-
  Antworten beenden den Wiederanlauf nicht.

Das Fenster wird nicht verlängert: Nach spätestens 15 Sekunden zählen weitere
fehlende Antworten wieder regulär, auch wenn Geräteinfo oder Status fehlen.
Während des Fensters bleiben fehlende Antworten als Wiederanlauf-Timeouts
sichtbar. Historische Fehler werden nicht gelöscht; andere Module behalten ihre
normale Überwachung. Kein neues Paketformat, keine Modul-/Displayänderung,
keine zusätzlichen Wartezyklen oder Heap-Allokationen.

Nur die verwendete MCU muss für diesen Test neu kompiliert und aktualisiert
werden. Bereits angefallene normale Timeout-Zähler verschwinden nicht rückwirkend.

## English

Prepared source for MCU-S3, MCU-P4 PRE-V3 and MCU-P4 PoE. The owner performs
firmware compilation, flashing and hardware testing; published 2.2.6RC packages
are unchanged.

After module OTA, valid INFO now confirms identity without ending recovery.
A subsequent validated regular status reply is required, with the existing
one-second minimum settling time retained. Supported success paths are JBC
`GET_STATE`, output/IO `GET_STATUS` or `GET_IO`, and display `DISPLAY_STATUS`
acknowledgements over both synchronous RS485 and asynchronous WiFi.

INFO alone, telemetry, cache/configuration replies and fast polls do not release
recovery. The existing 15-second deadline is unchanged: missing responses count
normally after expiry even when the handshake never completes. Recovery misses
remain in their separate counters. Historical errors and other modules' normal
monitoring are preserved. No new wire format, node firmware changes, waits or
heap allocations are introduced.

Only rebuild/update the MCU being tested. Existing normal timeout history is
not retroactively cleared.

## Checks

Host regressions use the actual registry, INFO lifecycle, completion helper and
timeout classification on all three MCU profiles. They cover identity followed
by status, early/missing/invalid INFO, the one-second guard, a fresh update,
independent peers, the 15-second deadline and unsigned `millis()` rollover.
Source checks verify the hook follows the existing status validation, including
both display transport paths. These are host tests, not a full ESP firmware
build or a hardware qualification.
