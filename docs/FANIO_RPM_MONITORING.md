> **Diese Anleitung wurde abgelöst / This guide has moved.**
>
> Aktuell: [Deutsch](de/fan-io.md) | [English](en/fan-io.md).
> Der folgende Text bleibt als historische Referenz erhalten und kann ältere Vorgaben enthalten.
> The text below is retained as a historical reference and may contain superseded instructions.

---

<details>
<summary>Historischer Anleitungstext / Historical guide text</summary>

# Fan/IO Mindestdrehzahl / Minimum Fan Speed

Vorbereitet: MCU 2.1.91RC, Fan/IO 1.1.86RC und Fan/IO Pro 1.1.82RC.
MCU und das betreffende Modul neu kompilieren und aktualisieren.

## Deutsch

Im GPIO-Hardware-Editor unter Absaugung / Luefter gibt es jetzt
**Mindestdrehzahl (RPM, 0 = aus)**. Der Wert wird im Modul gespeichert und
beim erneuten Oeffnen aus dessen Descriptor gelesen. Der Bereich ist 0..65535.
Die Eingabe ist nur bei aktiviertem Luefterausgang und zugewiesenem Tacho-GPIO
bedienbar. Ohne Tacho-Pin findet keine Drehzahlfehlerpruefung statt.

- 0 deaktiviert nur die zusaetzliche Mindestdrehzahl-Stoerung; Standard bleibt 0.
- Bei laufender Anforderung und positiver Drehzahl unterhalb des Grenzwerts
  wird nach der bestehenden Anlaufzeit von 2500 ms `FAULT_LOW_RPM` (0x0400) gesetzt.
- Gleichheit mit dem Grenzwert reicht aus. Eine ausreichende Drehzahl oder das
  Abschalten der Luefteranforderung loescht die Stoerung wieder.
- Bei 0 RPM bleibt die bisherige Stoerung fuer fehlende Rueckmeldung
  `FAULT_NO_TACH` (0x0100) aktiv. Diese wird nicht durch Mindestdrehzahl = 0 abgeschaltet.
- Die Messung erfolgt weiterhin etwa einmal pro Sekunde. Die bestehende
  Mindestanforderung von 10 % effektiver Leistung bei PWM bleibt unveraendert;
  bei reinem Relaisbetrieb zaehlt der eingeschaltete Ausgang.

Die Stoerung ist eine Meldung, keine automatische Abschaltung oder
sicherheitsgerichtete Ueberwachung. Der Grenzwert wird nicht automatisch aus
dem PWM-Sollwert berechnet. Bei der Auswahl auch die niedrigste genutzte
Luefterleistung und die eingestellten Impulse pro Umdrehung beruecksichtigen.

Der Hardwaredatei-Export ueber Browser und USB/SD enthaelt den Grenzwert in
Schema 3. Alte Dateien (Schema 1/2) ohne Grenzwert werden mit 0 importiert.
Ein nicht unterstuetzter Grenzwert wird nicht stillschweigend verworfen:
alte Modulfirmware blendet die Eingabe aus und nicht-nullwertige Importe
werden abgelehnt. Alte MCU-Kommandos behalten einen bereits gesetzten Grenzwert.

## English

The GPIO hardware editor now offers **Minimum speed (RPM, 0 = off)** for the
main fan output. The threshold is stored on the module and included in its
descriptor, and in browser/USB/SD hardware-file backups (schema 3).

The valid range is 0..65535 RPM. Zero disables only the optional low-speed
fault; missing tach feedback remains a separate fault. Monitoring requires
a configured tach GPIO and an active fan demand. The existing 2500 ms startup
grace, approximately one-second measurement cadence and 10 % effective PWM
demand threshold are unchanged. Relay-only mode uses the enabled output.

A positive measured speed below the threshold sets fault 0x0400 after startup.
At or above the threshold it clears. Zero RPM instead uses the existing 0x0100
missing-feedback fault. Neither fault implements an automatic emergency stop.
No expected RPM is inferred from the requested PWM level.

Hardware storage version 6 migrates versions 1 through 5 without losing GPIO,
LED or filter settings, with the new threshold disabled. Old structure padding
is not treated as an RPM value. Legacy 7-, 9- and 14-byte fan commands preserve
the threshold; the optional 16-byte command adds a little-endian uint16 at
offset 14. The descriptor advertises `fan_rpm_config=1` and `fan_min_rpm`.
Older module firmware continues to receive the original 14-byte command.

Hardware-file schemas 1 and 2 remain importable; missing thresholds default to
zero. Importing a nonzero threshold to unsupported module firmware is rejected.
Imports stage a draft only; the existing configuration transaction applies and
persists it together with the other settings when explicitly saved.

Host checks cover the actual module RPM evaluator and fan-command branch,
startup, zero feedback, equality, recovery, counter wrap, NVS migration and
persistence, file validation, old/new module saves and mobile/desktop layout.
Full firmware compilation and physical fan tests remain with the owner.

</details>
