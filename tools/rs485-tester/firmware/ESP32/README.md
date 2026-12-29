# Firmware 2.8.3-Preview - classic ESP32

## Deutsch

Gebaut mit Arduino-ESP32 3.3.12, FQBN esp32:esp32:esp32 und Standard-
Partitionsschema fuer 4 MiB Flash. Ohne PSRAM-Anforderung. Nur fuer den
klassischen ESP32, nicht fuer ESP32-S3, ESP32-P4 oder einen OFE-Busknoten.

| Datei | Verwendung |
| --- | --- |
| RS485-Lab-2.8.3-Preview-ESP32.bin | Normale Anwendung fuer den Update-Reiter des Testers |
| RS485-Lab-2.8.3-Preview-ESP32-merged.bin | Vollstaendige USB-Installation ab Adresse 0x0 |
| partitions.csv | Das verwendete Standard-Partitionsschema |
| build-info.json | Build-Ziel, Groessen und SHA-256-Pruefsummen |

Die merged.bin beinhaltet das komplette 4-MiB-Abbild und kann Einstellungen,
Referenzen und LittleFS-Daten ueberschreiben. Vor einer USB-Komplettinstallation
alles sichern. Die normale .bin aendert keine Partitionstabelle und eignet
sich nicht zur Migration eines unpassenden Partitionsschemas.

Der Bin-Export ist 1.226.032 Bytes gross. Der Compiler meldet 1.225.888 Bytes
Programmspeicher bei 1.310.720 Bytes App-Slot und 59.488 Bytes statischen RAM.
Runtime-Heap, Queue-/Ergebnis-Allokationen und physische UART-Signale sind
davon nicht als Hardwaretest abgedeckt.

Keine Firmware wurde automatisch geflasht. Die gewuenschte GPIO-Belegung
muss zum Board passen; GPIO16/17 sind bei manchen PSRAM-Boards belegt.
Nach dem Update die TTL-Referenz neu durchfuehren.

## English

Built with Arduino-ESP32 3.3.12 and FQBN esp32:esp32:esp32 for the classic
ESP32 and the default 4 MiB flash layout, without a PSRAM requirement.
Not for ESP32-S3/P4 and not an OFE bus-node firmware.

Use the normal .bin in the tester Update tab. The merged image is for a
full USB install at 0x0 and may overwrite settings, references and filesystem
data: back up first. App-only OTA does not change the partition table.

The build fits the default OTA slot. Hardware, runtime heap and physical
UART reliability still need testing. Nothing was flashed automatically.
Run the TTL reference test again after updating.

