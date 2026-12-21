# Signalwege und Logik Designer

[Handbuch](README.md) | [English](../en/automation.md)

Gilt für die [aktuelle Firmwarematrix](versions.md).
## Gemeinsamer Signalkatalog
Zusatzregeln und Designer verwenden denselben Fähigkeitskatalog mit Modul-/Kanalaliasen und Profil-Entitäten. Nur dafür deklarierte Signale sind als Haupteingang auswählbar. Hauptausgang gewählt bedeutet Auswahl; Hauptausgang aktiv bedeutet tatsächliche Ausgangsaktivität. Bei Fehlerdiagnose diese Zustände nicht gleichsetzen.
Systemeingänge umfassen unter anderem MCU-/Ausgangs-/Work-/Nachlaufzustände, JBC Work/Stand für einzelne oder alle Module, Verbindungs-/Fehlerzustände, Filterauswertung und Marker 1 bis 8. Das konkrete Angebot richtet sich nach Modul und aktueller Firmware.
## Zusatzregeln
Bis zu 16 einfache Regeln verbinden einen Eingang mit einer Aktion. Sie sind unabhängig davon einrichtbar, ob ein Haupteingang gewählt ist. Die gewünschte Regel speichern und mit echten Zustandswechseln prüfen.
Neben Modul-I/O sind beispielsweise Dauerlauf, Absaugstufen, Hauptauswahl, ECO-Sperre, Display-Wecken/Backlight und Marker als unterstützte Aktionen verfügbar. Ausgangsregeln werden bei Wiederkehr des Moduls mit dem gültigen Zustand synchronisiert.
## Boolesche Definitionen
| Grenze | Wert |
| --- | --- |
| gespeicherte Definitionen | 32 |
| Bausteine pro Definition, einschließlich Ein-/Ausgängen | 64 |
| Verbindungen pro Definition | 128 |
| serialisierte Definition | 24000 UTF-8-Bytes |
| verschiedene Laufzeit-Ausgangsziele aller aktiven Definitionen | 32 |
Der Editor liest Grenzen von der MCU. Überschrittene Pläne werden nicht still gekürzt; Speichern muss mit verständlicher Meldung scheitern, der gespeicherte Stand bleibt erhalten.
1. Slot wählen, Namen vergeben und echte Eingänge zuordnen.
2. UND/ODER/NICHT, Toggle, SR/RS, TON/TOF, Flankentrigger, Impuls oder Takt nach Bedarf verbinden.
3. Ausgangsziele bewusst zuweisen; unverbundene oder fehlende Geräte prüfen.
4. In Simulation testen. Simulationszustände sind keine bestätigten Hardwaremessungen und dürfen nicht als real geschalteter Ausgang interpretiert werden.
5. Speichern/aktivieren und im Live-Modus echte Zustände und Zeitglieder kontrollieren.
Verbinden per Ziehen oder unterstütztem Antippen; Portfang hebt das Ziel hervor. Mehrere Bausteine und Verbindungen können ausgewählt und gemeinsam bewegt/bearbeitet werden. Manuelle Leitungssegmente ergänzen das orthogonale Routing. Abbrechen einer Umverdrahtung erhält die ursprüngliche Verbindung.
## Zustände richtig auswerten
Timer- und Flankenausgänge sind nicht dasselbe wie dauerhaft HIGH. Bei R_TRIG -> Toggle/RS auf korrekten Eingang und einen tatsächlichen LOW-HIGH-Wechsel achten; eine bereits dauerhaft aktive Quelle erzeugt nicht fortlaufend neue Flanken.
Filterdaten gültig erfordert frische brauchbare Daten. Global bedeutet es mindestens einen gültigen Filter, nicht alle Filter gesund. Für gesunde Einzelauswertung: gültig UND NICHT bald wechseln UND NICHT ersetzen. NICHT allein macht unbekannte/offline Daten nicht zuverlässig gesund.
## Gemeinsame Systemaktionen
Mehrere Anforderungen an ECO-Sperre, Backlight oder Marker werden ODER-verknüpft. Deaktivieren/Löschen gibt nur die eigene Anforderung frei. Diese Laufzeitaktionen überschreiben keine gespeicherten Helligkeits- oder ECO-Einstellungen.
Display-Wecken ist eine Flankenaktion, kein dauerhaftes Wiederaufwecken bei HIGH. Marker starten nach MCU-Neustart LOW. Rückkopplungen ohne geeignete Zeitglieder vermeiden.
Weiter: [Profile](profiles.md), [Fan/IO](fan-io.md), [Diagnose](diagnostics.md).
