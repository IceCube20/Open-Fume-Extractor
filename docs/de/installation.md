# Installation und Inbetriebnahme

[Handbuch](README.md) | [English](../en/installation.md)

Gilt für die [aktuelle Firmwarematrix](versions.md).
## Voraussetzungen
Eine MCU-S3 (16 MiB Flash, 8 MiB OPI-PSRAM), eine Waveshare MCU-P4 PRE-V3 (16-MiB-Releaseprofil, 32 MiB PSRAM) oder eine MCU-P4 PoE V3.1+ (32-MiB-Profil, 32 MiB PSRAM), mindestens ein OFE-Modul und eine ausreichend dimensionierte Versorgung. Beide P4-Profile unterstützen 32 Module, S3 unterstützt 16. Vier verschiedene Display-Firmwares sind vorhanden.
Vor dem Verdrahten [Hardware und Pinouts](hardware.md) lesen. Nur eine MCU pro OFE-Bus betreiben. Der OFE-Bus ist von den lokalen JBC-, Weller- und Modbus-Verbindungen zu unterscheiden.
## Erstinstallation
1. Vorhandene Einstellungen und lokale Dateien sichern; angeschlossene Ausgänge und Geräte für den Test sicher stillsetzen.
2. Im [Web-Flasher](https://icecube20.github.io/Open-Fume-Extractor/) auf einem Desktop-Chrome/Edge den exakten Zieltyp wählen. Browser/OS müssen Web Serial unterstützen.
3. Das passende komplette `*-merged.bin` bei Adresse `0x0` über USB installieren. Beim Wechsel von Zieltyp oder Partitionslayout vollständig löschen; dadurch gehen Einstellungen und Dateien verloren.
4. Neustarten und die serielle Ausgabe mit 115200 Baud prüfen.
5. Die normale signierte `.bin` ist für spätere OTA-Updates, nicht für eine komplette Installation bei `0x0`.
Die PRE-V3- und PoE-P4-MCU sowie das ELECROW-P4-Display sind unterschiedliche Ziele. Flashgröße allein genügt nicht zur Auswahl. Siehe [Versionen](versions.md) und [Updates](updates.md).
## MCU einrichten
| Einstellung | Werkswert |
| --- | --- |
| Setup-WLAN | `OpenFumeExtractor-XXXXXXXX` |
| Setup-WLAN-Passwort | `extractor123` |
| Webbenutzer | `admin` |
| Webpasswort | `extractor123` |
1. Mit dem Setup-WLAN verbinden und die angezeigte MCU-IP öffnen.
2. Das Webpasswort bei der ersten Anmeldung ändern. Anschließend erscheint die Netzwerkseite; auch das automatische iPhone-WLAN-Anmeldefenster wird unterstützt. Bei Problemen die IP direkt in Safari öffnen.
3. WLAN und bei P4 bei Bedarf LAN einrichten. DHCP oder für jede Schnittstelle eine eigene gültige statische Konfiguration wählen.
4. Die neue IP oder den ausgegebenen `.local`-Hostnamen öffnen. Für produktive Installationen keine Werkszugangsdaten beibehalten.
## Bus und Signalweg
1. A, B und GND als Linie verbinden und die beiden physischen Enden mit jeweils 120 Ohm abschließen. Geräte nur spannungsfrei umverdrahten.
2. Unter Status oder Bus Diagnose Module suchen und nötigenfalls Adressen vergeben. Adressen und Seriennummern kontrollieren.
3. Auf der Statusseite bewusst Haupteingang und Hauptausgang wählen. Eine neue Installation startet ohne gewählten Haupteingang.
4. Leistung, Nachlauf, Kanalpolaritäten und Rückmeldungen prüfen. OFE-online bedeutet nicht automatisch, dass das angeschlossene Gerät verbunden ist.
5. Einstellungen, Modulprofile und gegebenenfalls Audiodateien sichern.
## Abnahme
Start/Stopp, Nachlauf, ausgefallenen Haupteingang/-ausgang, unterbrochene lokale Verbindungen, Neustart-Persistenz, Alarme, Displays und HA/MQTT testen. Ein konfigurierter Ausgang muss zur realen Schutz- und Leistungsbeschaltung passen. OFE ersetzt keine sicherheitsgerichtete Abschaltung.
Weiter: [MCU](mcu.md), [Module](modules.md), [Displays](displays.md), [Diagnose](diagnostics.md).
