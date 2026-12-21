> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Modullisten-Bedienung / Module List Controls

## Korrektur

Der bisherige Status-Refresh ersetzte alle Tabellenzeilen alle 500 ms. Ein
Refresh zwischen pointerdown und click konnte deshalb den ersten Mausklick
oder Fingertipp verschlucken. Ein vor oder waehrend eines POSTs gelesener
Status konnte nach dessen Abschluss ausserdem den alten Schaltzustand zeigen.

MCU 2.1.82RC erhaelt Zeilen anhand der Seriennummer und aktualisiert bestehende
DOM-Knoten. Die Bedienelemente bleiben dabei erhalten. Waehrend einer
Zeigergeste pausiert nur das Aktualisieren der Modultabelle bis nach click;
der uebrige Status, Busverkehr und die LED-Anzeige laufen unveraendert weiter.
Abgebrochene Gesten oder Fokusverlust geben diese Sperre wieder frei.

Jede Kontrollaktion erhoeht vor und nach dem POST einen lokalen Revisionswert.
Eine Statusantwort mit einer aelteren Revision wird fuer die Tabelle verworfen.
Die bestaetigte Lokalisierung bekommt sofort den richtigen Buttonzustand und
Titel; fehlgeschlagene Verbindungswarnungs-Aenderungen werden zurueckgenommen.
Gleichzeitige Aenderungen anderer Module werden nicht mehr still verworfen:
laufende Aktionen sind nach Seriennummer und Kontrollart getrennt gesperrt.

## Scope

Same implementation for MCU-S3, MCU-P4 PRE-V3 and MCU-P4 PoE. Only MCU firmware
requires rebuilding; module/display firmware and bus protocols are unchanged.
The 500 ms status polling cadence and required-output protection are unchanged.

Rows and controls retain identity across refreshes. A short pointer guard
preserves the original click target; request revisions reject snapshots read
before/during a write. Pending writes are keyed by UID and control kind.
The change does not add MCU runtime tasks, NVS writes or periodic network requests.

## Regression Checks

`node tools/tests/test_module_list_interaction.cjs` uses production row rendering,
control handlers and DOM reconciliation with a deliberately injected refresh
between press and release. It covers mouse/label/touch/keyboard activation,
cancelled gestures, stale pre-/in-flight responses, concurrent UIDs, keyboard
focus, live telemetry, readdressing, offline controls and module removal.

The original implementation reproducibly lost the first locator click under
this test. The browser test requires Playwright/Edge; it does not connect to
or change any physical MCU.
