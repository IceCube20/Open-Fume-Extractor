# P4 display timer / interrupt diagnostics

## Deutsch

Ab P4-Display **1.0.52RC** ist eine gezielte Diagnose standardmaessig aktiv.
Sie untersucht den Interrupt-Watchdog-Neustart, behebt ihn aber noch nicht.
Nur das P4-Display ist betroffen; MCU- und S3-Firmware bleiben unveraendert.

Nach dem eigenen Kompilieren und Flashen in der seriellen CLI:

```text
timerdiag
timerdiag previous
timerdiag reset
```

- `timerdiag`: aktuelle Messwerte, Maxima und bisher gesehene Auffaelligkeiten.
- `timerdiag previous`: letztes gueltiges Journal vom vorherigen Neustart.
- `timerdiag reset`: aktuelle Messreihe beim naechsten Interrupt zuruecksetzen;
  der gesicherte Datensatz des vorherigen Starts bleibt erhalten.

Ein GPTimer zaehlt kontinuierlich mit 1 MHz aus XTAL. Sein niederprioritaerer
Interrupt (Prioritaet 1, auf dem beim Start ausgegebenen Kern) liest alle etwa
50 ms `esp_timer_get_time()` und zwei Tick-Hook-Zaehler. Die Zaehler erfassen
ausgefuehrte Tick-Hooks je Kern, nicht den globalen FreeRTOS-Tickstand und
nicht direkt die physische Dauer einer Interruptsperre. Der GPTimer ist ein
separater Hardwarezaehler, aber kein unabhaengiger externer Quarz.

Die Ausgabe nennt die Differenz der beiden Zeitbasen, die groesste beobachtete
Interruptpause und Zeitfenster ohne Tick-Fortschritt. Flags sind hexadezimal:

| Bit | Beobachtung |
| --- | --- |
| `0x01` | `esp_timer` ist zwischen zwei Messungen zurueckgesprungen |
| `0x02` | Zeitdifferenzen weichen um mehr als 5 ms voneinander ab |
| `0x04` | GPTimer-Callback-Abstand groesser als 100 ms |
| `0x08` / `0x10` | Mindestens 100 ms ohne Tick-Fortschritt auf Kern 0 / 1 |
| `0x20` | Erneutes Setzen des Timeralarms fehlgeschlagen |

Zwei kleine Journalplaetze in RTC-NOINIT werden atomar, mit Schema und
Pruefsumme, beschrieben und explizit fuer Core-Dumps markiert. Ein abgebrochener
Schreibvorgang darf den anderen Platz nicht ungueltig machen. Am Start wird
ein gueltiger Datensatz einmal ausgegeben und fuer `previous` kopiert.
Er ist **kein Beweis fuer die Ursache** und nicht zwingend der exakte
Absturzzeitpunkt. Ein Stromverlust, manche Resetarten oder ein geaendertes
Speicherlayout koennen ihn unbrauchbar machen. Die Pruefung verwirft dann
ungueltige Daten. Es wird nichts regelmaessig in Flash/NVS geschrieben.

Wichtig: Flash-/Cache-Pausen, OTA und Startvorgaenge sind eingeschlossen. Beim
aktuellen SDK ist der GPTimer-Interrupt nicht cache-sicher; Flash-Schreiben
kann ihn verzoegern. Ein fehlendes Flag schliesst einen gleichzeitigen Stillstand
beider Kerne/Interrupts nicht aus: Dann kann auch die Diagnose nicht mehr laufen.
Die beiden Zeitwerte werden nacheinander gelesen; eine dazwischenliegende
hoeherpriorisierte ISR kann ebenfalls eine Zeitabweichung erzeugen. Der Observer
kann das Timing des seltenen Fehlers selbst beeinflussen.

Watchdog, WFI, CPU-/PSRAM-Takt und Render-/DMA-Einstellungen werden nicht
geaendert. Die ISR erzeugt weder Logs noch Heap-Allokationen und weckt keine
zusaetzliche Task. Der Treiber reserviert einmalig einen Hardwaretimer und
seinen Interrupt; bei Initialisierungsfehlern laeuft die Anwendung ohne Observer
weiter. Keine laufenden Performance-Logs. Optional globaler Buildschalter:
`-DOFE_P4_TIMER_DIAGNOSTICS=0` (muss auch fuer die `.cpp` gelten).

Nach einem neuen Absturz bitte Startlog inklusive `TIMER DIAG`, Ausgabe von
`timerdiag previous` und die **zu genau diesem Build passende ELF** sichern.
Core-Dumps koennen RAM-Daten enthalten und gehoeren nicht ungeprueft ins
oeffentliche Repository.

## English

P4 display **1.0.52RC** enables a focused observer for the interrupt-watchdog
resets. It is diagnostic instrumentation, not a confirmed fix. Use `timerdiag`
for current counters, `timerdiag previous` for the validated previous-boot
record, and `timerdiag reset` to reset the current series on its next callback.
There is no periodic serial output; a valid previous record is printed at boot.

A free-running 1 MHz XTAL GPTimer samples the SYSTIMER-backed `esp_timer` and
per-core tick-hook counters every approximately 50 ms, using a priority-1 ISR.
The counters identify timebase disagreement, long callback gaps and intervals
without tick-hook progress. They do not measure interrupt masking directly.
Both timebases may share the same crystal; this is a separate counter, not an
independent physical reference. Thresholds and flag bits are listed above.

A two-bank, checksummed RTC-NOINIT journal is explicitly included in core dumps.
Its last valid sample can survive a warm reset; power loss, some reset types and
layout changes may invalidate it. Records are validated before use. Current and
previous-boot records stay separate, including after a current-series reset.
No periodic flash writes, watchdog feeding/disabling, render changes or ISR
logging/allocations are introduced. A timer/interrupt is allocated once at
startup; failure disables the observer without aborting the display. Build with
`-DOFE_P4_TIMER_DIAGNOSTICS=0` globally to omit it.

OTA/cache-disabled periods and startup are included. The current SDK defers this
non-cache-safe GPTimer interrupt during flash operations. An observer gap or a
flag alone is not a root-cause diagnosis; a simultaneous interrupt freeze may
leave no flagged sample at all. The clocks are read sequentially, so preemption
by a higher-priority ISR can also create apparent clock skew. The observer can
also perturb fault timing.
After a crash, retain the startup log, `timerdiag previous` output and the exact
matching ELF. Keep raw dumps private until their RAM contents have been reviewed.

## SDK References

- [GPTimer, ESP-IDF 5.5.5](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32p4/api-reference/peripherals/gptimer.html)
- [ESP-IDF tick hooks](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32p4/api-reference/system/freertos_additions.html#esp-idf-tick-and-idle-hooks)
