# Firmware aus Quellen bauen

[Handbuch](README.md) | [English](../en/building.md)

Gilt für die [aktuelle Firmwarematrix](versions.md).
## Reproduzierbaren Stand wählen
Für den aktuellen Stand [Versionen](versions.md) und Release-Tag verwenden. Quellen und fertige Release-Dateien sind verschieden: eine geänderte Versionsdatei ist noch kein neu erzeugtes Image. Buildartefakte, SDK-Archive, Flashabbilder und private Schlüssel gehören nicht ins öffentliche Repository.
Getestete Basis: Arduino IDE 2.x; Arduino-ESP32 3.3.12 für MCU/Standardziele, 3.2.0 mit gepinntem High-Performance-SDK für S3 RGB. Aktuelle Displays nutzen LVGL 9.6.1; geprüfte 9.6.0 wird für RGB ebenfalls akzeptiert. GFX Library for Arduino 1.6.9, Adafruit NeoPixel 1.15.5 und PubSubClient3 3.3.0 entsprechen den dokumentierten Release-Builds. Das sind getestete Stände, keine Behauptung über neueste Upstream-Versionen.
## Zielordner und Profile
Sketche unter `OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3`, `OpenFumeExtractorMCU_P4`, `OpenFumeExtractorMCU_P4_POE` bzw. `Module/<Ziel>` direkt öffnen. Gleichnamige Haupt-`.ino` verwenden. Siehe [Quellreferenz](reference.md).
S3: 16 MiB Flash, OPI-PSRAM, mitgelieferte `partitions.csv`, tatsächliche OTA-Grenze 5242880 Byte. P4-MCUs: eigener PRE-V3-/PoE-SDK-/Revisionszweig, 16-/32-MiB-CSV. Keine S3-Tabelle in ein P4-Profil kopieren.
MCU-S3 ist die gemeinsame Anwendungsquelle für vorbereitete P4-MCUs. `python tools/boards/prepare_master_p4.py --check` und zusätzlich `--poe --check` prüfen die Ableitungen. Generierung ohne Check nur nach Prüfung lokaler Änderungen; private Konfigurationen bleiben ausgeschlossen.
## Display-SDKs
S3 RGB benötigt 64-Byte-DCache und PSRAM-XIP. Die Werkzeuge `tools/build_display_800x480_high_perf.ps1` und `tools/install_display_800x480_arduino.ps1` bereiten den gepinnten separaten SDK-/Boardbestand vor. Arduino IDE danach neu starten und das OFE-RGB-Board auswählen.
P4 RGB hat einen eigenen ELECROW-PRE-V3-High-Performance-Builder unter [P4-SDK](../../tools/boards/p4_high_perf_sdk/README.md) und `tools/install_display_p4_arduino.ps1`. Der Installer ersetzt kein fehlendes SDK durch irgendeinen Download. Software/PPA-Profile und bestätigte Render-Einstellungen beibehalten.
QSPI und ST7796 sind eigene Standard-Displayziele; deren GPIO-/Übertragungspfade nicht mit RGB vertauschen. Keine ungeprüften LVGL-, PSRAM- oder Flash-Takte verwenden.
## Community und Developer
`tools/build_community_release.ps1` baut alle drei MCU-Community-Varianten aus separaten Snapshots ohne private Konfiguration, exportiert aber flasht nicht. Private Developer-Builds gehören nicht in die öffentlichen Downloads.
Lokale Board-/Entwicklerkonfigurationen getrennt von öffentlichen Beispielen halten. Die Buildschalter stehen in `src/MasterBuildConfig.h`; HTTPS bleibt standardmäßig aus. Kein Geheimnis durch Änderung einer öffentlichen Beispielvorlage einchecken.
## Export und Signatur
Arduino-Export erzeugt App-, Bootloader-, Partitions- und gegebenenfalls Merge-Dateien. Die öffentliche normale OTA-Datei wird zusätzlich mit dem freigegebenen Schlüssel signiert. Selbst gebaute Firmware braucht für reguläres OTA einen vom Ziel vertrauten Schlüssel; USB-Flash bleibt der direkte Weg.
`python tools/ofe_firmware_sign.py --help` beschreibt das vorhandene Signierwerkzeug. Eigenen Schlüssel getrennt verwalten; der private Projekt-Releaseschlüssel wird nicht mitgeliefert.
## Vor einer Veröffentlichung
Quell-/Build-Version, Zeitstand, Architektur, P4-App-/Bootloader-Revision und tatsächliche Merge-Partitionstabelle prüfen. Die App muss in beide OTA-Slots passen und bei `0x10000` bytegleich im Merge enthalten sein.
Gezielte Tests unter `tools/tests` und passende MCU-/Modul-/Display-SDK-Prüfungen ausführen. Erst danach packen, signieren und Signatur prüfen. Ein erfolgreicher Host-/Syntax-Test ersetzt keinen Hardwaretest.
