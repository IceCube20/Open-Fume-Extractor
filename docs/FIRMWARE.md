# Firmware Files

Install a complete merged image with the [GitHub Pages web flasher](https://icecube20.github.io/Open-Fume-Extractor/).

Release tree generated: **2026-12-21**

The normal `.bin` files are Ed25519-signed OTA packages for the MCU web updater.
The `*-merged.bin` files are complete images for an initial USB flash at address `0x0`.

MCU-S3 and MCU-P4 retain the internal signature target `MASTER` and existing
download filenames for update compatibility. These are not device display names.

| Target | Version | Signature target | OTA file | Merged file |
|---|---:|---|---|---|
| Open Fume Extractor MCU-S3 | `2.1.97RC` | `MASTER` | [download](../firmware/OpenFumeExtractor-Master/OpenFumeExtractor-Master-2.1.97RC.bin) | [download](../firmware/OpenFumeExtractor-Master/OpenFumeExtractor-Master-2.1.97RC-merged.bin) |
| Open Fume Extractor MCU-P4 (Waveshare PRE-V3) | `2.1.97RC` | `MASTER` | [download](../firmware/OpenFumeExtractor-MCU-P4/OpenFumeExtractor-MCU-P4-2.1.97RC.bin) | [download](../firmware/OpenFumeExtractor-MCU-P4/OpenFumeExtractor-MCU-P4-2.1.97RC-merged.bin) |
| Open Fume Extractor MCU-P4 (Waveshare WIFI6-PoE-ETH V3.1+) | `2.1.97RC` | `MASTER` | [download](../firmware/OpenFumeExtractor-MCU-P4-POE/OpenFumeExtractor-MCU-P4-POE-2.1.97RC.bin) | [download](../firmware/OpenFumeExtractor-MCU-P4-POE/OpenFumeExtractor-MCU-P4-POE-2.1.97RC-merged.bin) |
| JBC FAE Bus | `1.1.77RC` | `JBC_BUS` | [download](../firmware/JBC-FAE-Bus/JBC-FAE-Bus-1.1.77RC.bin) | [download](../firmware/JBC-FAE-Bus/JBC-FAE-Bus-1.1.77RC-merged.bin) |
| JBC USB | `1.1.93RC` | `JBC_USB` | [download](../firmware/JBC-USB/JBC-USB-1.1.93RC.bin) | [download](../firmware/JBC-USB/JBC-USB-1.1.93RC-merged.bin) |
| Fan/IO | `1.1.87RC` | `FAN_IO` | [download](../firmware/Fan-IO/Fan-IO-1.1.87RC.bin) | [download](../firmware/Fan-IO/Fan-IO-1.1.87RC-merged.bin) |
| Fan/IO Pro | `1.1.83RC` | `FAN_IO_PRO` | [download](../firmware/Fan-IO-Pro/Fan-IO-Pro-1.1.83RC.bin) | [download](../firmware/Fan-IO-Pro/Fan-IO-Pro-1.1.83RC-merged.bin) |
| Weller Zero Smog | `1.1.91RC` | `WELLER_ZERO_SMOG` | [download](../firmware/Weller-Zero-Smog/Weller-Zero-Smog-1.1.91RC.bin) | [download](../firmware/Weller-Zero-Smog/Weller-Zero-Smog-1.1.91RC-merged.bin) |
| Display 320x480 | `1.4.59RC` | `DISPLAY_320X480` | [download](../firmware/Display-320x480/Display-320x480-1.4.59RC.bin) | [download](../firmware/Display-320x480/Display-320x480-1.4.59RC-merged.bin) |
| Display 800x480 | `1.4.89RC` | `DISPLAY_800X480` | [download](../firmware/Display-800x480/Display-800x480-1.4.89RC.bin) | [download](../firmware/Display-800x480/Display-800x480-1.4.89RC-merged.bin) |
| Display P4 800x480 (PRE-V3) | `1.0.49RC` | `DISPLAY_P4_800X480` | [download](../firmware/Display-P4-800x480/Display-P4-800x480-1.0.49RC.bin) | [download](../firmware/Display-P4-800x480/Display-P4-800x480-1.0.49RC-merged.bin) |
| Display ST7796 320x480 | `1.0.69RC` | `DISPLAY_ST7796_320X480` | [download](../firmware/Display-ST7796-320x480/Display-ST7796-320x480-1.0.69RC.bin) | [download](../firmware/Display-ST7796-320x480/Display-ST7796-320x480-1.0.69RC-merged.bin) |
| Universal RS232 | `1.0.87beta` | `UNIVERSAL_RS232` | [download](../firmware/Universal-RS232/Universal-RS232-1.0.87beta.bin) | [download](../firmware/Universal-RS232/Universal-RS232-1.0.87beta-merged.bin) |
| Modbus RTU | `1.0.74beta` | `MODBUS_RTU` | [download](../firmware/Modbus-RTU/Modbus-RTU-1.0.74beta.bin) | [download](../firmware/Modbus-RTU/Modbus-RTU-1.0.74beta-merged.bin) |

## SHA-256 checksums

- `e8bbe1ffcf73438a2c5a0431e02e86a3f3bb1ebb5cfce192a66772b5a6188b6c`  `OpenFumeExtractor-Master-2.1.97RC.bin`
- `9975557557b9ea25ad7174410123ccf5f80228d3b545f437e8ffb8c936b5031f`  `OpenFumeExtractor-Master-2.1.97RC-merged.bin`
- `31cd808a81b34a02bc37981d8b419b8d0dca9f89ee4422eecd68f04873f2314e`  `OpenFumeExtractor-MCU-P4-2.1.97RC.bin`
- `429f3ace4747ef2fd2de5524d27fb2ab4acf14618ad78f2054fa329eac9d0470`  `OpenFumeExtractor-MCU-P4-2.1.97RC-merged.bin`
- `a402e8afbac4a3aa0ae7a65597069c2e9f08d3df06d9077e9fe15a5c2a4a48e5`  `OpenFumeExtractor-MCU-P4-POE-2.1.97RC.bin`
- `9b321b1d95ad338fb49845046c3a3717365186eac70a5b6390d930fd4125fd22`  `OpenFumeExtractor-MCU-P4-POE-2.1.97RC-merged.bin`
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
- `f8e5dfaa121de3ddfc2b1b16e0fbf58e729d0bc6c08ae85f37ede4e5004e6a7b`  `Display-320x480-1.4.59RC.bin`
- `6a27b76c6c2f066483c83bbdd91578c08a0a93c970550569ec2037b98e443c12`  `Display-320x480-1.4.59RC-merged.bin`
- `2860e4efb3056ffc176b970073b0bc2b681efedb3233d87b3a039c73b36471c5`  `Display-800x480-1.4.89RC.bin`
- `af0bd0f9a48c520724d150f8f9b2d64c60e01c19a52c0de12efd12580e3dcc89`  `Display-800x480-1.4.89RC-merged.bin`
- `554039c674336334e78ae08f20158697cc56723c66a57fcded68935cfab0b669`  `Display-P4-800x480-1.0.49RC.bin`
- `60bd44c16eadfe5a59cd4aa899a212f419374a4d8943c70ccfac1fea3355cb3a`  `Display-P4-800x480-1.0.49RC-merged.bin`
- `58a9bd6545ea915b7475304184197a67e05d441981f7506b88dda077b9d918ee`  `Display-ST7796-320x480-1.0.69RC.bin`
- `c5e153e16d9c89547de0d96bd207788c73cd7a77425e09e2304bd299d75f34dc`  `Display-ST7796-320x480-1.0.69RC-merged.bin`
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
