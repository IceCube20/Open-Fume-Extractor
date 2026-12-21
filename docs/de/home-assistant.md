# Home Assistant und MQTT

[Handbuch](README.md) | [English](../en/home-assistant.md)

Gilt für die [aktuelle Firmwarematrix](versions.md).
## Native Integration
Die mit diesem Projekt veröffentlichte Integration hat Version 0.1.34rc1. Ihr eigener Releasezyklus ist unabhängig von MCU 2.2.1RC.
1. Das [Integrationsrepository](https://github.com/IceCube20/Open-Fume-Extractor-Home-Assistant) in HACS als benutzerdefiniertes Repository, Kategorie Integration, hinzufügen.
2. Installieren, Home Assistant neu starten und Open Fume Extractor unter Geräte & Dienste hinzufügen.
3. MCU-Adresse und Webzugangsdaten eingeben. Kein MQTT-Broker erforderlich.
4. Bei HTTPS zusätzlich Zertifikatsprüfung bzw. den richtigen Zertifikat-Fingerabdruck einrichten; siehe [Sicherheit](security.md).
Eine bestehende manuelle Installation kann über HACS aktualisiert werden, ohne Geräte, Entitäten und Automationen zu löschen. Das Repository ist nicht automatisch Teil des HACS-Standardkatalogs.
## Aktualisierung und Dashboard
Intervall 0,5 bis 60 Sekunden, Standard 5 Sekunden. Das ist eine Abtastvorgabe, keine garantierte Gesamtlatenz; MCU, Netzwerk, Bus und HA-Verarbeitung wirken mit. Langsame Entitäten von einer nur langsam animierten Karte unterscheiden.
Das automatische OFE-Dashboard in Einstellungen > Dashboards > Dashboard hinzufügen > Community-Dashboards anlegen. Es folgt dem Modulbestand. Die OFE-Übersicht kann auch in einem eigenen Dashboard verwendet werden. Spaltenauswahl auf einer ausreichend breiten Ansicht prüfen; ein übergeordnetes HA-Layout kann die Kartenbreite begrenzen.
Steuerelemente folgen Fähigkeiten und Verfügbarkeit. Lokalisieren und Verbindungsüberwachung gehören wie Neustart in die Diagnose. Fehlende/deaktivierte Entitäten zunächst in der Geräteverwaltung prüfen. Browserressourcen nach einem Update vollständig neu laden; YAML-Ressourcen bleiben gegebenenfalls manuell verwaltet.
OFE-/EVT-Animationen respektieren reduzierte Bewegung des Clients. Richtige Farben ohne Bewegung nur auf einem PC können daher eine Betriebssystem-/Browser-Einstellung sein.
## MQTT
1. Brokeradresse, Port und Zugangsdaten eintragen und MQTT aktivieren.
2. Für TLS eine passende vertrauenswürdige CA hinterlegen. TLS ohne gültige CA wird nicht heimlich unsicher verbunden.
3. Home-Assistant-Discovery vorbereiten/aktivieren; Standardpräfix ist `homeassistant`.
4. Nach Speichern MCU- und Modulgeräte auf Seriennummer, Namen und Entitäten prüfen.
MQTT und native HA sind unabhängige Anbindungen. Das TLS-Feld für MQTT schaltet nicht den Webserver auf HTTPS. Jede MCU benötigt eine eigene Identität; bei mehreren MCUs auf vermischte Topics/Seriennummern achten, keine Discovery-Daten einer fremden MCU löschen.
Module werden als eigene Geräte mit Aliasen und Profil-Entitäten veröffentlicht. Verfügbarkeit und zurückgezogene Deskriptoren sind zu beachten; ein ausbleibender Messwert darf nicht durch einen erfundenen Standardwert ersetzt werden.
## Fehlerdiagnose
MCU-IP im Browser prüfen, Protokoll HTTP/HTTPS abgleichen, Anmeldung testen und gezielt HA-Protokolle lesen. Nach einem Wechsel von HTTPS zu HTTP die Integration entsprechend neu konfigurieren; ein alter Pin erzwingt nicht dauerhaft HTTPS.
Browser-Zertifikatsausnahme und HA-Vertrauen sind voneinander unabhängig. Niemals komplette Backups, Brokerpasswörter oder private Schlüssel in öffentliche Fehlermeldungen kopieren.
