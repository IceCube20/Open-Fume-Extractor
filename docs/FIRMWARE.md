# Firmware Files

[Deutsches Handbuch und Firmwarematrix](de/versions.md) | [English handbook and firmware matrix](en/versions.md)

Normale signierte `.bin` für OTA, `-merged.bin` für vollständige USB-Installation ab `0x0`.
Beim MCU-S3 erfordert der Wechsel vom alten Partitionslayout eine einmalige USB-Neuinstallation mit vollständigem Löschen und vorheriger Sicherung.

Install a complete merged image with the [GitHub Pages web flasher](https://icecube20.github.io/Open-Fume-Extractor/).

Release tree generated: **2026-12-30**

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
| Open Fume Extractor MCU-S3 | `2.2.9RC` | `MASTER` | [download](../firmware/OpenFumeExtractor-Master/OpenFumeExtractor-Master-2.2.9RC.bin) | [download](../firmware/OpenFumeExtractor-Master/OpenFumeExtractor-Master-2.2.9RC-merged.bin) |
| Open Fume Extractor MCU-P4 (Waveshare PRE-V3) | `2.2.9RC` | `MASTER` | [download](../firmware/OpenFumeExtractor-MCU-P4/OpenFumeExtractor-MCU-P4-2.2.9RC.bin) | [download](../firmware/OpenFumeExtractor-MCU-P4/OpenFumeExtractor-MCU-P4-2.2.9RC-merged.bin) |
| Open Fume Extractor MCU-P4 (Waveshare WIFI6-PoE-ETH V3.1+) | `2.2.9RC` | `MASTER` | [download](../firmware/OpenFumeExtractor-MCU-P4-POE/OpenFumeExtractor-MCU-P4-POE-2.2.9RC.bin) | [download](../firmware/OpenFumeExtractor-MCU-P4-POE/OpenFumeExtractor-MCU-P4-POE-2.2.9RC-merged.bin) |
| JBC FAE Bus | `1.1.82RC` | `JBC_BUS` | [download](../firmware/JBC-FAE-Bus/JBC-FAE-Bus-1.1.82RC.bin) | [download](../firmware/JBC-FAE-Bus/JBC-FAE-Bus-1.1.82RC-merged.bin) |
| JBC USB | `1.1.97RC` | `JBC_USB` | [download](../firmware/JBC-USB/JBC-USB-1.1.97RC.bin) | [download](../firmware/JBC-USB/JBC-USB-1.1.97RC-merged.bin) |
| Fan/IO | `1.1.93RC` | `FAN_IO` | [download](../firmware/Fan-IO/Fan-IO-1.1.93RC.bin) | [download](../firmware/Fan-IO/Fan-IO-1.1.93RC-merged.bin) |
| Fan/IO Pro | `1.1.88RC` | `FAN_IO_PRO` | [download](../firmware/Fan-IO-Pro/Fan-IO-Pro-1.1.88RC.bin) | [download](../firmware/Fan-IO-Pro/Fan-IO-Pro-1.1.88RC-merged.bin) |
| Weller Zero Smog | `1.1.96RC` | `WELLER_ZERO_SMOG` | [download](../firmware/Weller-Zero-Smog/Weller-Zero-Smog-1.1.96RC.bin) | [download](../firmware/Weller-Zero-Smog/Weller-Zero-Smog-1.1.96RC-merged.bin) |
| Display 320x480 | `1.4.66RC` | `DISPLAY_320X480` | [download](../firmware/Display-320x480/Display-320x480-1.4.66RC.bin) | [download](../firmware/Display-320x480/Display-320x480-1.4.66RC-merged.bin) |
| Display 800x480 | `1.4.97RC` | `DISPLAY_800X480` | [download](../firmware/Display-800x480/Display-800x480-1.4.97RC.bin) | [download](../firmware/Display-800x480/Display-800x480-1.4.97RC-merged.bin) |
| Display P4 800x480 (PRE-V3) | `1.0.57RC` | `DISPLAY_P4_800X480` | [download](../firmware/Display-P4-800x480/Display-P4-800x480-1.0.57RC.bin) | [download](../firmware/Display-P4-800x480/Display-P4-800x480-1.0.57RC-merged.bin) |
| Display ST7796 320x480 | `1.0.76RC` | `DISPLAY_ST7796_320X480` | [download](../firmware/Display-ST7796-320x480/Display-ST7796-320x480-1.0.76RC.bin) | [download](../firmware/Display-ST7796-320x480/Display-ST7796-320x480-1.0.76RC-merged.bin) |
| Universal RS232 | `1.0.91beta` | `UNIVERSAL_RS232` | [download](../firmware/Universal-RS232/Universal-RS232-1.0.91beta.bin) | [download](../firmware/Universal-RS232/Universal-RS232-1.0.91beta-merged.bin) |
| Modbus RTU | `1.0.78beta` | `MODBUS_RTU` | [download](../firmware/Modbus-RTU/Modbus-RTU-1.0.78beta.bin) | [download](../firmware/Modbus-RTU/Modbus-RTU-1.0.78beta-merged.bin) |

## SHA-256 checksums

- `8eefc673e82c437eb7e0ff5faa04ac9b749370ed55dadb75554b510daa4baa40`  `OpenFumeExtractor-Master-2.2.9RC.bin`
- `821fd9e760c72a0c29695cd9f1f614eae35e10949493ddf21441f6afd49af217`  `OpenFumeExtractor-Master-2.2.9RC-merged.bin`
- `65478e667529551fa335af6b6f8ba6f812f489001f110d98b60a912299a9832d`  `OpenFumeExtractor-MCU-P4-2.2.9RC.bin`
- `19bc65acaab084ecf874a3d089a4d6c33bae9a1c06bc77f075429668cc918042`  `OpenFumeExtractor-MCU-P4-2.2.9RC-merged.bin`
- `aedb69cf5009fb7024fa8fde2a9e13ae1eb418d0a51db0c473a12da17e0f51e6`  `OpenFumeExtractor-MCU-P4-POE-2.2.9RC.bin`
- `2eef31d7970fc0a9451a9a4a97736dc31aa9f3aa07b8eadd1ed01fffc4b79edd`  `OpenFumeExtractor-MCU-P4-POE-2.2.9RC-merged.bin`
- `77aac692ee4dec36cdadb2cdf59b2b70e469bf95ec9ee4c02912b7b3a29e1387`  `JBC-FAE-Bus-1.1.82RC.bin`
- `02b1f6f496e284d1d1935c4428691740a8729c4bf9e9a3ae42d843bc363bb10b`  `JBC-FAE-Bus-1.1.82RC-merged.bin`
- `f0b61c76118a1991dda72b6137b8efb82003f634aee5eab24c0ce1c80f9238c4`  `JBC-USB-1.1.97RC.bin`
- `128649b844776695c548a32ba74ccc1f27a422d0557ae79acb88acececd5cb32`  `JBC-USB-1.1.97RC-merged.bin`
- `0217420ab75b74efaac16d2a60e0e5f2602e328f8387051dd0bb33034121b6fd`  `Fan-IO-1.1.93RC.bin`
- `6514288caeb278e08ce9de5e5fc7d8324777ca1253caf32a33e91a343bc5bbc2`  `Fan-IO-1.1.93RC-merged.bin`
- `7af555c24d369eff859a36da84e0fa00e36b24e3cde7da2fe0b5c0b3bbd7b921`  `Fan-IO-Pro-1.1.88RC.bin`
- `4798a0b0968a3f46d159cdf3187f64d7cafc138c13001cc455bcdebdf020d0e2`  `Fan-IO-Pro-1.1.88RC-merged.bin`
- `7bba8fff9050f6d583c08c2156219479a818a745cca37a04d8988ad06e949cae`  `Weller-Zero-Smog-1.1.96RC.bin`
- `65f562c3c1b9b199344179adce73b569df5fb20b9eb775cc2647b133e22bee71`  `Weller-Zero-Smog-1.1.96RC-merged.bin`
- `8d672ab26ef32b1ef326ec83902d7d53ca2d1ead0879ede42f44dfe1296d9b5c`  `Display-320x480-1.4.66RC.bin`
- `aa5992b4e7db6b002f5f9061a08584e06a6f8f888167949c2f74a7ea80e67b6d`  `Display-320x480-1.4.66RC-merged.bin`
- `6518ee44f25cb36be4a77858d2c43f034ff145a25654de9a98f60729f837a845`  `Display-800x480-1.4.97RC.bin`
- `0991b29144048a4940573a43bd5bd40d658a1923c6f38fa3e77406a72fb8a812`  `Display-800x480-1.4.97RC-merged.bin`
- `b6c4c61d6ab8bc4c362e80971461ef5c8a1b8adedc73f9032a66fde411111c26`  `Display-P4-800x480-1.0.57RC.bin`
- `520854de12369888eaeebbdf5e438c98ee6532ae845b5d80eccd7968ae2d9f77`  `Display-P4-800x480-1.0.57RC-merged.bin`
- `f68a27cc0f6f493d394f6658439ab4cfe319ee66c7b016581244aac87d4b72b5`  `Display-ST7796-320x480-1.0.76RC.bin`
- `da24775035531d758fc3f84ef67fc543df984f24785b693d09db425442b07bf6`  `Display-ST7796-320x480-1.0.76RC-merged.bin`
- `f567415790058c24bc6349393184387f0598ca510747ee045198d86e45c6a274`  `Universal-RS232-1.0.91beta.bin`
- `b608e10259814ecf4467e8e7a67c1e80704d3039bcb250060926eb664a007682`  `Universal-RS232-1.0.91beta-merged.bin`
- `965979998b8d760afb0cc23c8cab9d2cf8477469a72ea9b9bcf2d8d5c3e6ace4`  `Modbus-RTU-1.0.78beta.bin`
- `c6a510cf56a179ea37d44516c4020bbaa0db985cd1e7d1a1d86e80f4c41e5b69`  `Modbus-RTU-1.0.78beta-merged.bin`

## Update rules

- Never use a merged image in the web updater.
- Never flash an OTA package at address `0x0`.
- Display 320x480, Display 800x480 and Display ST7796 320x480 are different firmware targets.
- Display P4 800x480 requires the ELECROW PRE-V3 hardware/SDK profile; never use an S3 image on it.
- MCU-P4 PRE-V3 and MCU-P4 WIFI6-PoE-ETH V3.1+ use different silicon/board profiles; choose the exact board.
- The web updater rejects a file whose target or Ed25519 signature does not match the selected device.
