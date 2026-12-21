> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# MCU Diagnostics and Eco / Diagnose und Energiesparen

## Deutsch

Ab MCU 2.1.75RC gehoeren die adressbezogenen Busdiagnosezaehler zur aktuellen
Modulerkennung. Entfernt ein ausdruecklicher Modulscan ein nicht mehr vorhandenes
Modul, werden dessen Diagnosewerte ebenfalls entfernt. Bei neuer Erkennung beginnt
die Statistik neu. Ein voruebergehender Verbindungsverlust oder eine normale
INFO-Aktualisierung loescht die Historie dagegen nicht. Die globalen CRC-/LEN-/ESC-
Zaehler bleiben seit MCU-Start erhalten; sie sind keiner einzelnen Modulidentitaet
sicher zuzuordnen.

Ein erwarteter Neustart nach einem Modulupdate erzeugt keine kuenstlichen fuenf
Timeouts mehr. Der Wiederanlauf wird vor dem Ende der aktiven Updatephase markiert.
Eine INFO-Antwort in der ersten Sekunde beendet diese Schutzphase noch nicht, da
sie von der alten Firmware vor deren verzoegertem Neustart kommen kann. Die
Wiederanlaufphase ist auf 15 Sekunden begrenzt. Echte Fehler waehrend Update oder
Recovery bleiben in den dafuer vorgesehenen Kategorien sichtbar; Fehler anderer
Module werden nicht unterdrueckt.

Ab MCU 2.1.76RC zaehlt der automatische INFO-Scan fehlender Adressen nicht mehr
als Benutzer- oder Geraeteaktivitaet. Er laeuft im Hintergrund und beendet den
Energiesparmodus nicht, setzt auch dessen Wartezeit nicht zurueck. Ein bewusst
gestarteter vollstaendiger Scan, Updates, Trace-Aufzeichnung und echte
Work-/Eingangs-/Ausgangsaktivitaet behalten ihre bisherige Wirkung.

Neu zu bauen sind fuer diese beiden Korrekturen nur die drei MCU-Varianten.
Die UID-Suche benoetigt zusaetzlich die aktualisierten Module aus der
[UID-Dokumentation](UID-Discovery-2.1.74RC.md).

## English

Since MCU 2.1.75RC, per-address diagnostics follow the detected module record.
Explicit scan removal and subsequent detection start a fresh per-module history.
Ordinary reconnects and INFO refreshes retain it. Global physical CRC, LEN and ESC
counters retain their since-boot history; an unverified damaged header cannot
reliably identify the responsible device.

Successful module OTA no longer fabricates five timeout events for the expected
reboot. Recovery is armed before OTA flags are cleared. INFO received in the
first second cannot end recovery prematurely; the existing 15-second upper bound
still applies. Actual update/recovery failures remain classified and visible,
and unrelated peers retain ordinary timeout accounting.

Since MCU 2.1.76RC, automatic missing-address INFO scans do not wake Eco or reset
its idle timer. Foreground scans, traces, firmware updates, automation inhibits
and actual work/input/output/after-run/continuous activity remain wake reasons.
This does not ignore all scans or suppress real device activity.

Regression coverage compiles the actual lifecycle and power-save methods for
S3, P4 PRE-V3 and P4 PoE. Virtual-clock tests cover ten background scans across
20 simulated minutes, entry at the original idle deadline, real wake conditions,
MCU replacement, retries and clock rollover. These are native tests, not a
substitute for a long-running test on each physical board.
