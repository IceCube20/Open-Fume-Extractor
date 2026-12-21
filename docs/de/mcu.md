# MCU und Weboberfläche

[Handbuch](README.md) | [English](../en/mcu.md)

Gilt für die [aktuelle Firmwarematrix](versions.md).
## Status und Navigation
Status zeigt Absaugung, Alarmzentrale, MCU-System, Signalwege und Module. Netzwerk/System enthält Netzwerk, Anmeldung, Hardwaredaten, MQTT, LEDs, Energiesparen, P4-Audio und Sicherungen. Updates, Bus Diagnose, Logik Designer und auf P4 USB / SD sind eigene Seiten.
Auto/Hell/Dunkel folgt entweder dem Browser oder der gewählten Darstellung. Die Sprachwahl bleibt beim Neuladen erhalten. Browserbezogene Einstellungen gelten nicht automatisch für andere Geräte. Breite Tabellen können auf dem Handy horizontal gescrollt werden.
## Netzwerk
MCU-S3 nutzt WLAN. Die P4-MCUs bevorzugen eine betriebsbereite Ethernet-Verbindung und suspendieren dann WLAN; nach LAN-Ausfall kann WLAN übernehmen. Verbindungsart, Linkgeschwindigkeit und IP kontrollieren. Für WLAN und LAN getrennte IPv4-Einstellungen verwenden, nicht dieselbe statische IP gleichzeitig auf zwei aktiven Geräten oder Schnittstellen.
Das LAN-Symbol zeigt Link und eine visualisierte Aktivität. Seine Browseranimation ist kein unmittelbares Auslesen der physischen Port-LED. NTP benötigt eine funktionierende Route und DNS; eine IP im Router allein beweist weder Webzugriff noch Zeitsynchronisation.
## Suchen und Adressen
Module scannen startet eine Vordergrundsuche; Adressvergabe behebt doppelte Werksadressen. Die Seriennummer identifiziert das Modul auch bei geänderter Adresse. Explizites Entfernen durch den Scan und erneutes Erkennen beginnt die zugehörige Adressdiagnose neu. Automatische Hintergrundsuche ist kein Ersatz für die Kontrolle des Ergebnisses.
Nur direkt an das Modul adressierte MCU-Anfragen begründen dessen grünen Verbindungsstatus. Allgemeine Broadcasts allein reichen nicht. Ein bereits bestehender Kontakt kann durch gültige LED-Synchronisation erhalten bleiben.
## Hauptsignalweg und Absaugung
Haupteingang und Hauptausgang getrennt wählen. Alle JBC-Module, einzelne JBC-Signale, native I/O- und passend deklarierte Profil-Eingänge stehen nach Fähigkeit zur Verfügung. Nicht jede beliebige Entität ist ein Haupteingang.
Automatische Ausgangswahl nutzt ein geeignetes Online-Modul; eine manuelle Wahl bleibt explizit. Einen fehlenden gewählten Ausgang nicht durch Stummschalten optionaler Warnungen kaschieren.
Niedrig/Mittel/Hoch/Benutzer, Benutzerleistung, Work-/Stand-Nachlauf, optionale Nachlaufleistung, Stand Intakes und Dauerlauf einstellen und real prüfen. Grenzen kommen vom gewählten Ausgang. Änderungen werden teilweise verzögert zusammengefasst gespeichert, um Flash-Schreibvorgänge zu begrenzen.
## Modulbedienung
Aliase aus dem Modul gelten auch für Signalmenüs und Integrationen. Verbindungsüberwachung betrifft nur optionale lokale Verbindungswarnungen. Rohstatus bleibt sichtbar; Offline-OFE-Knoten und benötigte ausgefallene Ausgänge bleiben Fehler.
Lokalisieren schaltet blau/weißes EVT-Blinken ein/aus. Unterstützte Displays zeigen einen Lokalisierungsdialog. Updates und kritische Zustände haben Vorrang. Nach verlorenem MCU-Kontakt läuft die Anzeige aus.
## Energiesparen und LEDs
Energiesparen aktivieren und die Inaktivitätszeit speichern. Echter Work-, Ein-/Ausgangs-, Trace-, Update- oder manueller Scanbedarf kann es verlassen. Hintergrundsuche nach fehlenden Adressen soll den Idle-Zähler nicht dauernd zurücksetzen. Die normalen OFE-/EVT-Zustände bleiben bei reduzierter Helligkeit erkennbar.
Wenn es unerwartet aufwacht, echte Eingangszustände, Dauerlauf, Regeln, Logik und aktive Ausgänge prüfen, auch bei schreibenden Profilen ohne Rücklesung. Sollwert und bestätigte Rückmeldung sind nicht gleichbedeutend.
## Sicherung und Wiederherstellung
JSON-Backup herunterladen oder auf P4 auf USB/SD speichern. Es enthält Zugangsdaten und Zertifikate: geschützt aufbewahren. Wiederherstellung ist eine bewusste Aktion und kann einen Neustart auslösen. Danach Netzwerk, Zuordnungen, Regeln, Integrationen und Displaykopplung kontrollieren.
Modul-Hardwareprofile und Audiodateien zusätzlich sichern; das MCU-Backup ist kein vollständiges Flash-Abbild aller Geräte.
Weiter: [Automatisierung](automation.md), [Sicherheit](security.md), [Integrationen](home-assistant.md), [Audio](audio.md).
