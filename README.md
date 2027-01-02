# Open Fume Extractor

Modulare Absaugsteuerung mit MCU-S3 oder MCU-P4, OFE-RS485-Bus, Gerätemodulen, vier Displayvarianten, Weboberfläche und Home Assistant.

Modular fume-extraction control with MCU-S3 or MCU-P4, an OFE RS485 bus, device modules, four display variants, a web interface and Home Assistant.

**[Deutsches Handbuch](docs/de/README.md) | [English Handbook](docs/en/README.md)**

MCU **2.2.9RC** · [Firmwarematrix / Firmware matrix](docs/en/versions.md) · [Downloads und Prüfsummen / Downloads and checksums](docs/FIRMWARE.md)

**OFE Companion für Android / for Android** · [APK herunterladen / Download APK](https://github.com/IceCube20/Open-Fume-Extractor/releases/download/companion-0.2.13-test/OFE-Companion-0.2.13-test.apk) · [Kurzanleitung / Quick start](https://github.com/IceCube20/Open-Fume-Extractor/releases/tag/companion-0.2.13-test)

## Projekt / Project

**[Interaktive OFE-Demo öffnen / Open the interactive OFE demo](https://icecube20.github.io/Open-Fume-Extractor/demo/)**

MCU-Weboberfläche und bedienbares 800×480-Display mit gemeinsam simulierten Modulen,
Absaugsteuerung, Alarmen und Logikeditor. Keine echte Hardware erforderlich.
MCU web UI and interactive 800×480 display with shared simulated modules,
extraction controls, alarms and Logic Designer. No physical hardware required.

[Demo-Umfang und Grenzen / Demo scope and limitations](demo/README.md)

[Galerie mit Videos und Displayfotos / Gallery with videos and display photos](docs/PROJECT-GALLERY.md).
Private Kennungen sind verdeckt; fremde Gehäusedateien werden nicht mitgeliefert.
Identifiers are masked; third-party enclosure designs are not included.

## Einstieg / Getting Started

- [Browser-Flasher / Browser flasher](https://icecube20.github.io/Open-Fume-Extractor/)
- [Einrichtung](docs/de/installation.md) / [Installation](docs/en/installation.md)
- [Pinbelegung](docs/de/hardware.md) / [Pinouts](docs/en/hardware.md)
- [MCU und Netzwerk](docs/de/mcu.md) / [MCU and networking](docs/en/mcu.md)
- [Module](docs/de/modules.md) / [Modules](docs/en/modules.md)
- [Displays und Alarme](docs/de/displays.md) / [Displays and alarms](docs/en/displays.md)

**MCU-S3:** Beim Wechsel vom alten Layout auf zwei 5-MiB-OTA-Slots Einstellungen sichern, vollständig löschen und per USB flashen. Normales App-OTA ändert keine Partitionstabelle. Bereits migrierte Geräte brauchen keinen erneuten Voll-Erase.

**MCU-S3:** Migrating from the old layout to two 5 MiB OTA slots requires backups, full erase and USB installation. Ordinary app OTA does not change partitions. Already migrated devices do not need another full erase.

Normale signierte `.bin` für OTA, `-merged.bin` für vollständige USB-Installation ab `0x0`. Use the signed normal `.bin` for OTA and `-merged.bin` for full USB installation at `0x0`. Board, Chip und Revision müssen passen / match board, chip and revision.

## Funktionen / Features

- MCU-S3: 16 Module / modules; beide MCU-P4 / both MCU-P4: 32.
- JBC FAE/USB, Weller, Fan/IO, Fan/IO Pro, Universal RS232 und / and Modbus RTU.
- [Routing und Logik](docs/de/automation.md) / [Routing and logic](docs/en/automation.md).
- [GPIO, RPM und LEDs](docs/de/fan-io.md) / [GPIO, RPM and LEDs](docs/en/fan-io.md).
- [USB/SD-Dateiverwaltung](docs/de/storage.md) / [USB/SD file management](docs/en/storage.md) (MCU-P4).
- [Audio und eigene Sounds](docs/de/audio.md) / [Audio and custom sounds](docs/en/audio.md) (MCU-P4).
- [Home Assistant und MQTT](docs/de/home-assistant.md) / [Home Assistant and MQTT](docs/en/home-assistant.md).
- [Sicherheit, HTTPS/TLS](docs/de/security.md) / [Security, HTTPS/TLS](docs/en/security.md).
- [Firmware- und C6-Updates](docs/de/updates.md) / [Firmware and C6 updates](docs/en/updates.md).
- [Bauen und Entwickeln](docs/de/building.md) / [Build and development](docs/en/building.md).
- [CLI, Reset- und Absturzdiagnose](docs/de/node-crash-diagnostics.md) / [CLI, reset and crash diagnostics](docs/en/node-crash-diagnostics.md).
- [OFE Crash Viewer](tools/crash-report-viewer/README.md) / [English guide](tools/crash-report-viewer/README.en.md) · [Windows tool ZIP](tools/OFE-Crash-Viewer.zip).

Die native [Home-Assistant-Integration](https://github.com/IceCube20/Open-Fume-Extractor-Home-Assistant) wird in HACS als benutzerdefiniertes Repository (Integration) hinzugefügt, nicht über die Standardliste.
The native integration is installed as a HACS custom repository (Integration), not a default catalogue entry. MQTT is optional.

[OFE Sound Editor](https://icecube20.github.io/Open-Fume-Extractor/tools/sound-editor/) · [Portable ZIP](tools/OFE-Sound-Editor.zip) · [Release 2.2.9RC](docs/RELEASE-2.2.9RC.md) · [Historische Referenzen / Historical references](docs/REFERENCE-INDEX.md)

## Quellcode / Source

- [MCU-S3](OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/)
- [MCU-P4 PRE-V3](OpenFumeExtractorMaster/OpenFumeExtractorMCU_P4/)
- [MCU-P4 PoE V3.1+](OpenFumeExtractorMaster/OpenFumeExtractorMCU_P4_POE/)
- [Module und Displays / Modules and displays](Module/)
- [Profile](profiles/) · [Werkzeuge / Tools](tools/)
- [RS485 Lab / Transceiver-Tester](tools/rs485-tester/) (eigenstaendiges ESP32-Messwerkzeug / standalone ESP32 bench tool)
- [Entwicklerreferenz](docs/de/reference.md) / [Developer reference](docs/en/reference.md)

Technische Dateinamen und das Signaturziel `MASTER` bleiben für Kompatibilität erhalten. Benutzerseitige Gerätenamen sind MCU-S3/MCU-P4.
Technical filenames and the `MASTER` signature target remain for compatibility; user-facing device names are MCU-S3/MCU-P4.

## Lizenz / License

Originaler OFE-Quellcode / Original OFE source: [GPL-3.0-or-later](https://github.com/IceCube20/Open-Fume-Extractor/blob/main/LICENSE).
Drittanbieter behalten ihre Lizenzen / Third-party components retain their licenses: [Third-party notices](https://github.com/IceCube20/Open-Fume-Extractor/blob/main/THIRD_PARTY_NOTICES.md).
