# USB- und SD-Dateiverwaltung

[Handbuch](README.md) | [English](../en/storage.md)

Gilt für die [aktuelle Firmwarematrix](versions.md).
## Verfügbarkeit und Auswahl
Nur die beiden unterstützten P4-MCU-Profile haben den Dateimanager. S3 hat ihn nicht. Den nativen Hostanschluss verwenden, nicht automatisch den USB-UART-Programmieranschluss. Vorhandene Host-Jumper passend zum exakten Board einstellen.
Bis zu vier kompatible USB-Massenspeicher über einen geeigneten Hub und eine SD-Karte. Es gibt jeweils ein aktives Operationsziel; SD verbraucht keinen USB-Platz. Versorgung des Hubs und seiner Geräte beachten.
Mit gesicherten FAT32-Medien beginnen. USB-Gerät erkannt ist nicht gleich Dateisystem bereit. Laufwerk anhand Name, Kapazität und Identität wählen. Laufwerksnummern sind keine physischen Portnummern.
## Dateien und Ordner
Unter USB / SD oder über das Speichersymbol im Header öffnen. Baum auf-/zuklappen, Ordner wählen, suchen/filtern/sortieren. Dateien hoch-/herunterladen, Ordner anlegen, Dateien und Ordner umbenennen oder innerhalb desselben Laufwerks verschieben.
Bestehende Ziele werden nicht überschrieben; Ordner nicht in sich selbst verschieben. Löschen von Ordnern setzt leere Ordner voraus. Kein Papierkorb, rekursives Löschen, Formatieren oder laufwerksübergreifendes Kopieren/Verschieben.
Die begrenzte Übersicht erfasst bis zu 128 Dateien und 64 Ordner in sechs Ebenen. Eine abgeschnittene Liste bedeutet nicht, dass restliche Dateien gelöscht sind. Namen unter 96 Byte, vollständige Pfade unter 384 Byte halten. Verbotene Anfangszeichen und Traversal-Komponenten vermeiden.
## OFE-Dateien speichern und laden
Bei Backup, Trace, Diagnose, Profil oder Hardwaredatei den jeweiligen Export wählen, Zielmedium/-ordner und Dateinamen bestätigen. Der Export ist nicht auf einen festen OFE-Ordner beschränkt.
Von USB/SD laden öffnet einen kontextbezogenen Dateidialog. Profile/Harewaredateien werden zuerst Entwürfe im Editor. Backup-Wiederherstellung und MCU-/Modul-/C6-Updates bleiben separate bestätigte Aktionen mit ihren normalen Prüfungen.
Dateiendung allein beweist weder Gültigkeit noch die passende Firmwarearchitektur. Browserimport/-export ohne Wechselmedium bleibt verfügbar.
## Grenzen und Übertragung
Der alte pauschale 6-MiB-Dateitransferdeckel gilt nicht mehr. Der VFS-Dateioffset begrenzt gewöhnliche Dateien derzeit auf 2147483647 Byte; freier Platz und Dateisystem können früher begrenzen. Firmware-, Profil-, Backup- und Audioimporte haben eigene kleinere Limits.
Übertragungsrate und Restzeit sind gemessene End-to-End-Werte, nicht die theoretische USB-/SD-Linkrate. Gleiches Medium, gleiche Datei und gleiche Verbindung vergleichen. Eine hohe Linkgeschwindigkeit garantiert keine bestimmte HTTP-Schreibrate.
## Sicher entfernen und Fehler
Abschluss abwarten und Auswerfen vor dem Abziehen benutzen. Nicht während Schreiben Laufwerk, Strom oder Verbindung wechseln. Nach Browserabbruch kann ein temporärer Upload zurückbleiben; auf dem richtigen Medium prüfen. Fehler dürfen nicht still auf einen anderen Datenträger umleiten.
Wenn Windows ein Medium nicht öffnet, zunächst anderen Port, direkte Verbindung und Datenträgerzustand prüfen, nicht sofort formatieren. USB-Diagnosen sind im Entwicklermodus sichtbar: Root-Link, Konfiguration, MSC und Mount sind verschiedene Schritte.
Ein Medium ist kein alleiniges Backup. Zugangsdaten in OFE-Backups schützen.
