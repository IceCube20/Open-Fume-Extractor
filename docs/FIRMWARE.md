# Firmware Files

[Deutsches Handbuch und Firmwarematrix](de/versions.md) | [English handbook and firmware matrix](en/versions.md)

Normale signierte `.bin` für OTA, `-merged.bin` für vollständige USB-Installation
ab `0x0`. Beim MCU-S3 ist für den Wechsel vom alten Partitionslayout eine
einmalige USB-Neuinstallation mit vollständigem Löschen und vorheriger Sicherung nötig.

Install a complete merged image with the [GitHub Pages web flasher](https://icecube20.github.io/Open-Fume-Extractor/).

Release tree generated: **2026-12-21**

The normal `.bin` files are Ed25519-signed OTA packages for the MCU web updater.
The `*-merged.bin` files are complete images for an initial USB flash at address `0x0`.

MCU-S3 and MCU-P4 retain the internal signature target `MASTER` and existing
download filenames for update compatibility. These are not device display names.

## MCU-S3 partition migration

The current MCU-S3 complete image uses two **5 MiB OTA slots**. When migrating
from the older layout, back up configuration and local files, perform a
**full-flash erase and USB installation**, then restore the backups. Ordinary
app OTA does not update the partition table. Firmware version alone is not
proof of the installed layout. P4 partition layouts are unchanged.
See the [migration guide](MCU-S3-5MiB-OTA-2.1.98RC.md).

| Target | Version | Signature target | OTA file | Merged file |
|---|---:|---|---|---|
| Open Fume Extractor MCU-S3 | `2.2.1RC` | `MASTER` | [download](../firmware/OpenFumeExtractor-Master/OpenFumeExtractor-Master-2.2.1RC.bin) | [download](../firmware/OpenFumeExtractor-Master/OpenFumeExtractor-Master-2.2.1RC-merged.bin) |
| Open Fume Extractor MCU-P4 (Waveshare PRE-V3) | `2.2.1RC` | `MASTER` | [download](../firmware/OpenFumeExtractor-MCU-P4/OpenFumeExtractor-MCU-P4-2.2.1RC.bin) | [download](../firmware/OpenFumeExtractor-MCU-P4/OpenFumeExtractor-MCU-P4-2.2.1RC-merged.bin) |
| Open Fume Extractor MCU-P4 (Waveshare WIFI6-PoE-ETH V3.1+) | `2.2.1RC` | `MASTER` | [download](../firmware/OpenFumeExtractor-MCU-P4-POE/OpenFumeExtractor-MCU-P4-POE-2.2.1RC.bin) | [download](../firmware/OpenFumeExtractor-MCU-P4-POE/OpenFumeExtractor-MCU-P4-POE-2.2.1RC-merged.bin) |
| JBC FAE Bus | `1.1.77RC` | `JBC_BUS` | [download](../firmware/JBC-FAE-Bus/JBC-FAE-Bus-1.1.77RC.bin) | [download](../firmware/JBC-FAE-Bus/JBC-FAE-Bus-1.1.77RC-merged.bin) |
| JBC USB | `1.1.93RC` | `JBC_USB` | [download](../firmware/JBC-USB/JBC-USB-1.1.93RC.bin) | [download](../firmware/JBC-USB/JBC-USB-1.1.93RC-merged.bin) |
| Fan/IO | `1.1.87RC` | `FAN_IO` | [download](../firmware/Fan-IO/Fan-IO-1.1.87RC.bin) | [download](../firmware/Fan-IO/Fan-IO-1.1.87RC-merged.bin) |
| Fan/IO Pro | `1.1.83RC` | `FAN_IO_PRO` | [download](../firmware/Fan-IO-Pro/Fan-IO-Pro-1.1.83RC.bin) | [download](../firmware/Fan-IO-Pro/Fan-IO-Pro-1.1.83RC-merged.bin) |
| Weller Zero Smog | `1.1.91RC` | `WELLER_ZERO_SMOG` | [download](../firmware/Weller-Zero-Smog/Weller-Zero-Smog-1.1.91RC.bin) | [download](../firmware/Weller-Zero-Smog/Weller-Zero-Smog-1.1.91RC-merged.bin) |
| Display 320x480 | `1.4.61RC` | `DISPLAY_320X480` | [download](../firmware/Display-320x480/Display-320x480-1.4.61RC.bin) | [download](../firmware/Display-320x480/Display-320x480-1.4.61RC-merged.bin) |
| Display 800x480 | `1.4.91RC` | `DISPLAY_800X480` | [download](../firmware/Display-800x480/Display-800x480-1.4.91RC.bin) | [download](../firmware/Display-800x480/Display-800x480-1.4.91RC-merged.bin) |
| Display P4 800x480 (PRE-V3) | `1.0.51RC` | `DISPLAY_P4_800X480` | [download](../firmware/Display-P4-800x480/Display-P4-800x480-1.0.51RC.bin) | [download](../firmware/Display-P4-800x480/Display-P4-800x480-1.0.51RC-merged.bin) |
| Display ST7796 320x480 | `1.0.71RC` | `DISPLAY_ST7796_320X480` | [download](../firmware/Display-ST7796-320x480/Display-ST7796-320x480-1.0.71RC.bin) | [download](../firmware/Display-ST7796-320x480/Display-ST7796-320x480-1.0.71RC-merged.bin) |
| Universal RS232 | `1.0.87beta` | `UNIVERSAL_RS232` | [download](../firmware/Universal-RS232/Universal-RS232-1.0.87beta.bin) | [download](../firmware/Universal-RS232/Universal-RS232-1.0.87beta-merged.bin) |
| Modbus RTU | `1.0.74beta` | `MODBUS_RTU` | [download](../firmware/Modbus-RTU/Modbus-RTU-1.0.74beta.bin) | [download](../firmware/Modbus-RTU/Modbus-RTU-1.0.74beta-merged.bin) |

## SHA-256 checksums

- `cc9ab21451acdb2285e7e2f97ff2363e1effe96c5a0faef8ac0c4017f68c6c0f`  `OpenFumeExtractor-Master-2.2.1RC.bin`
- `4b13eb0b276dd35aaed5517f0e738bf4581e90bf4b1d2a822be2df00ebfb25da`  `OpenFumeExtractor-Master-2.2.1RC-merged.bin`
- `2018a7fa294fda7cb6468e65afa1ada9bbbf8579a77ca3da2df119c24e1bbd8b`  `OpenFumeExtractor-MCU-P4-2.2.1RC.bin`
- `cbd3a74090ff2cdbfd2d92e6d80e401d5dae0486a53c43191811bb3c7fbab30c`  `OpenFumeExtractor-MCU-P4-2.2.1RC-merged.bin`
- `34f3424dcad3abbb4f2032b87c0b91fa1e9dddfa370b458bfdfcb6491a1778a6`  `OpenFumeExtractor-MCU-P4-POE-2.2.1RC.bin`
- `eff84d4e3040f0c33e5f88101fb47f70bedd4bd46ed5c10bf114b835fc09ba48`  `OpenFumeExtractor-MCU-P4-POE-2.2.1RC-merged.bin`
- `787615a0e4c81110078d4b4d7122b44e5920eeade3f5ecfb54a2bfa3838a82b4`  `JBC-FAE-Bus-1.1.77RC.bin`
- `ad9be6d2b1aa91a9ddca89249a3ae4ca66234bf4b628070954fe4923b8800def`  `JBC-FAE-Bus-1.1.77RC-merged.bin`
- `e2f220bdaae35c04fbc03caf16976a169b60b87cd7285ee872d13bb0d48b456a`  `JBC-USB-1.1.93RC.bin`
- `b89ec2f383c0c41dcc53b9646cda83c7a809558579fb376a9cb2a535d2ae1779`  `JBC-USB-1.1.93RC-merged.bin`
- `1cbffbd0f8e961272a587fbc46eb3ff9b2c48520c2ce8a802b430a6305b4848e`  `Fan-IO-1.1.87RC.bin`
- `db73b6a89ecbf8541a1eac9f7ce881cff151be1014c89781eff1d87fd9967693`  `Fan-IO-1.1.87RC-merged.bin`
- `9ed1b173633e1cbcf88ab20c2fb0e6f8583ce59a43653dc4d08e34b6f8ae5193`  `Fan-IO-Pro-1.1.83RC.bin`
- `1cf7a2ccde6b84817e7fee4ee242c6a0a6e31861e70a7418320142da9c1abab6`  `Fan-IO-Pro-1.1.83RC-merged.bin`
- `cd0460527c8d843e69e2348c87d9211db7a6845eb949eb2b52a16a27df80e245`  `Weller-Zero-Smog-1.1.91RC.bin`
- `35fc9b0ed4c38f858d1e7aa8d2afab2789499662b5861c74c50fdcdd5dd0c5c3`  `Weller-Zero-Smog-1.1.91RC-merged.bin`
- `281d478aebead08622cbfe5f72e84fb59db2e5551aceb6635277f51a521840fc`  `Display-320x480-1.4.61RC.bin`
- `5602f895009c42b2e629731e0066ecfcb2bdebdc1f930af1e1fe95749a8c0f32`  `Display-320x480-1.4.61RC-merged.bin`
- `ef8123f43073274b0fa6fefd4b1066aef4badcffa90f4a387039833a1b27feaf`  `Display-800x480-1.4.91RC.bin`
- `dbc7d115f5e83d8c7801a9e2b0be16664c2c552cb3731a04324d76525ac80277`  `Display-800x480-1.4.91RC-merged.bin`
- `e890caeceb93e160344b9c982be52711ed3bc05d0a0f24dec9d0bb858b1de1e7`  `Display-P4-800x480-1.0.51RC.bin`
- `1d90b731263e80933e200a901fa4499d77ddd26f4c59cb9bbcc25f6b7444220c`  `Display-P4-800x480-1.0.51RC-merged.bin`
- `442f053ebff90d868ef27a22ddd69481e8d0716bd206dfd7b6f257ed14777fad`  `Display-ST7796-320x480-1.0.71RC.bin`
- `e0c8f434200c3b268591217f363f5ea9943b3c6f5ce884633c2459676f3a617a`  `Display-ST7796-320x480-1.0.71RC-merged.bin`
- `67ffd94a6f3f63d5c98409834bf8b876e171194a5b9c631639ccf511ee30cd5f`  `Universal-RS232-1.0.87beta.bin`
- `9d7046993f94dba2a63b30929a35739b6e04685a409e68431e2b84985085ecad`  `Universal-RS232-1.0.87beta-merged.bin`
- `ae164761acd06ab278849674b04d24cd60714a49fd1e8d7c64bf43d43cf947f9`  `Modbus-RTU-1.0.74beta.bin`
- `32c901369d876596553e4834ad07c965e217f7112049c556ed1ef93ecd0bb9ff`  `Modbus-RTU-1.0.74beta-merged.bin`

## Update rules

- Never use a merged image in the web updater.
- Never flash an OTA package at address `0x0`.
- Display 320x480, Display 800x480 and Display ST7796 320x480 are different firmware targets.
- Display P4 800x480 requires the ELECROW PRE-V3 hardware/SDK profile; never use an S3 image on it.
- MCU-P4 PRE-V3 and MCU-P4 WIFI6-PoE-ETH V3.1+ use different silicon/board profiles; choose the exact board.
- The web updater rejects a file whose target or Ed25519 signature does not match the selected device.
