> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# MCU-S3: 5-MiB-OTA-Slots / 5 MiB OTA Slots

## Deutsch

Ab Quellstand 2.1.98RC nutzen beide OTA-App-Partitionen des MCU-S3 jeweils
5 MiB. Das Board benötigt weiterhin 16 MiB Flash und 8 MiB OPI-PSRAM.
CPU-Takt, RAM-Nutzung und Firmwarefunktionen werden durch diese Umstellung
nicht verändert. Die veröffentlichten 2.1.97RC-Dateien behalten ihr altes Layout.

| Partition | Neue Adresse | Größe |
| --- | ---: | ---: |
| otadata | `0xE000` | 8 KiB |
| app0 / ota_0 | `0x10000` | 5 MiB (`0x500000`) |
| app1 / ota_1 | `0x510000` | 5 MiB (`0x500000`) |
| nvs | `0xA10000` | 256 KiB |
| spiffs (LittleFS) | `0xA50000` | 5,625 MiB (`0x5A0000`) |
| coredump | `0xFF0000` | 64 KiB |

Die Partitionsdatei liegt im normalen S3-Sketch unter
`OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/partitions.csv`.
Maßgeblich ist die aktive `partitions.csv`. Der frühere alternative Dateiname
`partitions_16mb_large_nvs.csv` ist für den Build nicht erforderlich. Falls diese
optionale Datei noch vorhanden ist, muss ihr Inhalt mit der aktiven Datei übereinstimmen.
Die App bleibt für Erstinstallationen an `0x10000`. Beide Slots sind gleich groß;
das Schema endet bei `0x1000000` und passt überschneidungsfrei in 16 MiB Flash.

### Einmalige Umstellung von 2.1.97RC und älter

Ein normales App-OTA schreibt weder Partitionslayout noch Bootloader neu.
**Nicht einfach die neue App per OTA installieren und von größeren Slots ausgehen.**
NVS und LittleFS liegen an neuen Adressen; vorhandene Daten werden nicht
automatisch umgezogen. Ein USB-Upload ohne vollständiges Löschen ist deshalb
keine unterstützte Migration.

1. Vor dem Löschen unter Netzwerk/System ein JSON-Backup herunterladen.
   Prüfen, dass es die aktuelle Konfiguration und Logikdefinitionen enthält.
   Zusätzlich benötigte lokale Dateien separat sichern. Ein JSON-Backup ist
   kein vollständiges Flash-Abbild und enthält sensible Zugangsdaten.
2. Den normalen `OpenFumeExtractorMCU_S3.ino` öffnen. **ESP32S3 Dev Module**,
   **16 MB Flash**, **OPI-PSRAM** und **Partition Scheme: Custom** wählen.
   **Erase All Flash Before Sketch Upload: Enabled** nur für diese Migration
   einschalten. Neu kompilieren und normal über USB hochladen, einschließlich
   Bootloader und Partitionsdatei. Keine alte exportierte Binärdatei verwenden.
3. Danach **Erase All Flash Before Sketch Upload wieder auf Disabled** stellen.
   Netzwerk bei Bedarf neu einrichten und das JSON-Backup importieren.
   Lokale Dateien separat wiederherstellen. Bei neu erzeugten HTTPS-Zertifikaten
   gegebenenfalls den Fingerabdruck in Home Assistant aktualisieren.
4. Module, Einstellungen und Logik prüfen. Ein nachfolgendes normales MCU-OTA
   mit einer frischen Firmware testen; erst die tatsächlich installierte
   Partitionstabelle bestimmt das Größenlimit, nicht die Versionsanzeige.

Alternativ kann ein frisch erzeugtes vollständiges `*-merged.bin` über einen
Flasher mit vollständigem Löschen an Adresse `0x0` installiert werden.
Ein normales App-Image gehört nicht an `0x0`; ein Merged-Image nicht ins OTA.

Die beiden P4-Boards behalten ihre bisherigen aktiven `partitions.csv`-Layouts.
Die P4-Vorbereitung übernimmt die S3-spezifische alternative CSV nicht mehr.
Displays und andere Module werden nicht umpartitioniert.

## English

Starting with source version 2.1.98RC, MCU-S3 uses two 5 MiB OTA slots, a 256 KiB
NVS partition, 5.625 MiB LittleFS and a 64 KiB coredump partition. It still requires
16 MiB flash and 8 MiB OPI PSRAM. The table above lists the exact offsets and
sizes. P4, display and interface-module active partition layouts are unchanged.

**Migration requires backup, full-flash erase and USB installation.** App OTA
does not install the new table. NVS and LittleFS move, so existing settings and
files are not relocated automatically. Download and check the configuration
JSON backup, including logic definitions, and separately preserve required local
files before erasing. A JSON backup is not a full-flash backup and contains secrets.

Compile the current normal MCU-S3 sketch with ESP32S3 Dev Module, 16 MB flash,
OPI PSRAM and Custom partitions. Enable **Erase All Flash Before Sketch Upload**
for the migration, then perform a normal USB upload including bootloader and
partition table. Restore that option to **Disabled** afterward, set up networking
and restore configuration/files. Alternatively, flash a freshly built merged
image at `0x0` after a full erase. Never use an old export for this migration.
Verify configuration and normal OTA after installation. The installed table,
not the application version string, determines the actual OTA-slot capacity.

The build scripts use a 5,242,880-byte application limit. Arduino's generic
Custom board-size display can differ; it is not proof of the installed layout.
Published 2.1.97RC images remain unchanged. No device is flashed by preparing
these sources or running the partition-table checks.
