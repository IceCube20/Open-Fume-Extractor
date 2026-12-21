# Firmware- und C6-Updates

[Handbuch](README.md) | [English](../en/updates.md)

Gilt für die [aktuelle Firmwarematrix](versions.md).
## Richtige Datei wählen
Aktuelle Ziele/Versionen stehen in der [Matrix](versions.md), Downloads im [Firmwarekatalog](../FIRMWARE.md). Normale signierte `.bin` für OTA, vollständige `*-merged.bin` nur für USB-Erstinstallation bei `0x0`.
Vorher sichern. MCU-S3/P4 werden auch anhand ESP-Image-Header, Chip und Revision geprüft. PRE-V3-P4 und PoE V3 sind nicht austauschbar; PoE 301..399 und PRE-V3 1..199 gelten für App und Bootloader der Releaseprofile. Entwicklermodus ist kein Ersatz für kompatible Hardware.
## MCU und Module
1. Updates öffnen und für Module das Ziel ausdrücklich wählen.
2. Browserdatei oder auf P4 Von USB/SD installieren auswählen.
3. Erkannten Typ und Version prüfen und Installation separat bestätigen.
4. Strom und Transport stabil halten. Modul-OTA verwendet RS485 oder bei gekoppelten Displays den authentifizierten WLAN-Tunnel.
5. Abschluss/Neustart abwarten, neue Version und Onlinezustand kontrollieren.
Abbrechen bewusst einmal auslösen und Freigabe des Updatezustands abwarten. Bei Browserneuladen vor erneutem Start den tatsächlichen Zustand prüfen. Bei unbootbarem Ziel passende vollständige USB-Wiederherstellung verwenden.
## MCU-S3-Partitionsmigration
Seit dem 5-MiB-Layout liegen zwei OTA-Slots bei `0x10000` und `0x510000`, jeweils `0x500000` Byte. NVS/LittleFS liegen gegenüber dem alten Layout anders.
Wenn noch die alte Tabelle installiert ist: Einstellungen und Dateien sichern, vollständig löschen, korrektes Komplettimage per USB schreiben und Sicherungen prüfen/wiederherstellen. App-OTA installiert keine neue Tabelle. Eine Versionsnummer allein beweist das Layout nicht. Bereits migrierte Geräte müssen diesen Schritt nicht erneut ausführen.
## C6: Treiber und Funk-Firmware
Nur die P4-MCUs besitzen diesen MCU-Updater. ESP-Hosted im MCU ist die eingebundene Hostbibliothek; C6-Firmware ist die Version des Funkchips. Gleiche Versionsnummern sind keine allgemeine Voraussetzung, Abweichungen aber nur nach passender Freigabe verwenden.
Der OFE-Katalog unterscheidet Board, Host-SDK und exaktes Image. Für die veröffentlichten Arduino-3.3.12-/IDF-5.5.5-/Hosted-2.12.13-Profile gilt:
| Boardprofil | freigegebene C6-Version |
| --- | --- |
| Waveshare PRE-V3 | 2.12.13 |
| Waveshare PoE V3 allgemein | 2.12.13 |
| explizit geprüftes PoE V3.2 / 32-MiB-Profil | 2.13.1, zusätzlich passend gefilterte Baseline |
Maßgeblich ist die tatsächlich zum Gerät passende [Katalogdatei](../../updates/hosted-c6-v2.json), nicht irgendeine im Internet höhere Nummer.
## C6 sicher ausführen
Ethernet verwenden, Konfiguration sichern und einen funktionierenden Wiederherstellungsweg vorab klären. Firmware laden und Größe/Hash/Chip prüfen, dann separat starten. WLAN/Bluetooth werden unterbrochen; danach startet die MCU neu.
Eine Versionsabfrage braucht funktionierenden Transport und unterstützte RPC-Antworten. `C6_UNAVAILABLE` oder eine leere Versionsanzeige beweist nicht automatisch einen defekten Chip; Startlog und Transportzustand prüfen. Ein P4 kann einen nicht antwortenden C6 nicht grundsätzlich über SDIO retten.
Der private Entwicklermodus bietet kontrollierte Espressif-Testversionen und Rückwechsel. Ein Upstream-Fund ist keine automatische OFE-Freigabe. Unbekannte Versionen/Legacy-SDIO-Wiederherstellung verlangen bewusste Bestätigung und einen geprüften direkten Rückweg. Der [separate C6-LAN-Flasher](../../OpenFumeExtractorMaster/C6_Update_P4_Waveshare_LAN/README.md) ist eine temporäre eigene Anwendung, nicht die normale MCU-Firmware.
## Freigabeworkflow
Der Upstream-Watcher meldet neue Images als Prüfhinweis. Er ändert weder Freigabekatalog noch Geräte automatisch. Erst boardgenaue Prüfung von WLAN, Bluetooth, LAN, Update und Wiederherstellung sowie Herkunft/Hash erlaubt eine neue Freigabe.
