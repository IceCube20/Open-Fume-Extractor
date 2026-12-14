# Firmware Files

Install a complete merged image with the [GitHub Pages web flasher](https://icecube20.github.io/Open-Fume-Extractor/).

Release tree updated: **2026-12-14**

The normal `.bin` files are Ed25519-signed OTA packages for the master web updater.
The `*-merged.bin` files are complete images for an initial USB flash at address `0x0`.

| Target | Version | Signature target | OTA file | Merged file |
|---|---:|---|---|---|
| OpenFumeExtractor-Master | `2.1.89RC` | `MASTER` | [download](../firmware/OpenFumeExtractor-Master/OpenFumeExtractor-Master-2.1.89RC.bin) | [download](../firmware/OpenFumeExtractor-Master/OpenFumeExtractor-Master-2.1.89RC-merged.bin) |
| OpenFumeExtractor-MCU-P4 | `2.1.89RC` | `MASTER` | [download](../firmware/OpenFumeExtractor-MCU-P4/OpenFumeExtractor-MCU-P4-2.1.89RC.bin) | [download](../firmware/OpenFumeExtractor-MCU-P4/OpenFumeExtractor-MCU-P4-2.1.89RC-merged.bin) |
| OpenFumeExtractor-MCU-P4-POE | `2.1.89RC` | `MASTER` | [download](../firmware/OpenFumeExtractor-MCU-P4-POE/OpenFumeExtractor-MCU-P4-POE-2.1.89RC.bin) | [download](../firmware/OpenFumeExtractor-MCU-P4-POE/OpenFumeExtractor-MCU-P4-POE-2.1.89RC-merged.bin) |
| JBC-FAE-Bus | `1.1.75RC` | `JBC_BUS` | [download](../firmware/JBC-FAE-Bus/JBC-FAE-Bus-1.1.75RC.bin) | [download](../firmware/JBC-FAE-Bus/JBC-FAE-Bus-1.1.75RC-merged.bin) |
| JBC-USB | `1.1.91RC` | `JBC_USB` | [download](../firmware/JBC-USB/JBC-USB-1.1.91RC.bin) | [download](../firmware/JBC-USB/JBC-USB-1.1.91RC-merged.bin) |
| Fan-IO | `1.1.84RC` | `FAN_IO` | [download](../firmware/Fan-IO/Fan-IO-1.1.84RC.bin) | [download](../firmware/Fan-IO/Fan-IO-1.1.84RC-merged.bin) |
| Fan-IO-Pro | `1.1.80RC` | `FAN_IO_PRO` | [download](../firmware/Fan-IO-Pro/Fan-IO-Pro-1.1.80RC.bin) | [download](../firmware/Fan-IO-Pro/Fan-IO-Pro-1.1.80RC-merged.bin) |
| Weller-Zero-Smog | `1.1.89RC` | `WELLER_ZERO_SMOG` | [download](../firmware/Weller-Zero-Smog/Weller-Zero-Smog-1.1.89RC.bin) | [download](../firmware/Weller-Zero-Smog/Weller-Zero-Smog-1.1.89RC-merged.bin) |
| Display-320x480 | `1.4.48RC` | `DISPLAY_320X480` | [download](../firmware/Display-320x480/Display-320x480-1.4.48RC.bin) | [download](../firmware/Display-320x480/Display-320x480-1.4.48RC-merged.bin) |
| Display-800x480 | `1.4.78RC` | `DISPLAY_800X480` | [download](../firmware/Display-800x480/Display-800x480-1.4.78RC.bin) | [download](../firmware/Display-800x480/Display-800x480-1.4.78RC-merged.bin) |
| Display-P4-800x480 | `1.0.35RC` | `DISPLAY_P4_800X480` | [download](../firmware/Display-P4-800x480/Display-P4-800x480-1.0.35RC.bin) | [download](../firmware/Display-P4-800x480/Display-P4-800x480-1.0.35RC-merged.bin) |
| Display-ST7796-320x480 | `1.0.58RC` | `DISPLAY_ST7796_320X480` | [download](../firmware/Display-ST7796-320x480/Display-ST7796-320x480-1.0.58RC.bin) | [download](../firmware/Display-ST7796-320x480/Display-ST7796-320x480-1.0.58RC-merged.bin) |
| Universal-RS232 | `1.0.85beta` | `UNIVERSAL_RS232` | [download](../firmware/Universal-RS232/Universal-RS232-1.0.85beta.bin) | [download](../firmware/Universal-RS232/Universal-RS232-1.0.85beta-merged.bin) |
| Modbus-RTU | `1.0.72beta` | `MODBUS_RTU` | [download](../firmware/Modbus-RTU/Modbus-RTU-1.0.72beta.bin) | [download](../firmware/Modbus-RTU/Modbus-RTU-1.0.72beta-merged.bin) |

## SHA-256 checksums

- `1226a97204bcd917ba6a734370b0648f3569f45359d13a0526696208faa7510e`  `OpenFumeExtractor-MCU-P4-POE-2.1.89RC.bin`
- `f41238f16ba32c5eb77d4cf604e21ae49074b9c69ef2b18f1ee8e6841de950da`  `OpenFumeExtractor-MCU-P4-POE-2.1.89RC-merged.bin`

- `ef7c357d56f94c5a993625e282017306de8fcd6f2c29a5935e40e20f4c12c183`  `OpenFumeExtractor-MCU-P4-2.1.89RC.bin`
- `948a7c01de3f092329e5824b6bce5eaccd653f1872dcb8377cee924c77dae40a`  `OpenFumeExtractor-MCU-P4-2.1.89RC-merged.bin`

- `4bc5452d7326186d18067b4c7c5e80d17a9f64e25d1ac5e46c7eefba18cc7ae9`  `OpenFumeExtractor-Master-2.1.89RC.bin`
- `44acd5828bf5a2ce8df7554673df6aca93cc3f2cf3f1011da1fb117bea8c0838`  `OpenFumeExtractor-Master-2.1.89RC-merged.bin`

- `28d2f7ea24c4ac267ae6c7c314954af566bc6eabb5879fb0e435faeac8d5c24a`  `Display-P4-800x480-1.0.35RC.bin`
- `d2a683a955cf856b06da4bb5d3d946251c54aa7877dd148bf0a20f1b23fa5efb`  `Display-P4-800x480-1.0.35RC-merged.bin`

- `d54f855abe6b9620086088b0fc89642d7c376c8b4ed7ebacf4c50090cd9c39c7`  `Display-800x480-1.4.78RC.bin`
- `3a8c35308d11d1bcd7a3bc89b1f2e6900d38568d76631027ca60a3a2ab96419f`  `Display-800x480-1.4.78RC-merged.bin`



- `7fbede756c565129d29f91dc9ecbc99bacdcf28c72cb974e36fc72dc45183e4c`  `JBC-FAE-Bus-1.1.75RC.bin`
- `6f6e3cfdb8819e20bcd9bfad8ae970bfae8bec6665871e914b176ef21d0dd58a`  `JBC-FAE-Bus-1.1.75RC-merged.bin`
- `07294fc46b3bf5b64ee939f96b88149b11bd794d823c7e36f9badcb4c81c1332`  `JBC-USB-1.1.91RC.bin`
- `b531974bf0cc879438e81a489a692c14483f9e6bd67d643f34ea5c89b38cafe8`  `JBC-USB-1.1.91RC-merged.bin`
- `f38214c136fabf389d3ef09925c9f8c30630073b55bb3e2b919e18db4f055138`  `Fan-IO-1.1.84RC.bin`
- `3e4826397d5300a399bdbbeb8a71939deadb29b24baa8576e59a0ddef2987e55`  `Fan-IO-1.1.84RC-merged.bin`
- `19e55c6ac7620b177ecaec870d67989f4f9e69d1d93ba1d043c188a926073c48`  `Fan-IO-Pro-1.1.80RC.bin`
- `0f4354784871168d443f3985bed5864dc5b6c35d2f386934947c8417d9a8909a`  `Fan-IO-Pro-1.1.80RC-merged.bin`
- `ccc3e3c28e84992194bda04ebacca45d143dd5f3f8af029efeedff745bd5b515`  `Weller-Zero-Smog-1.1.89RC.bin`
- `1ec3614e29621cccf0caf89765ed51eda4a1353ad3135e58df2dcdedfc868877`  `Weller-Zero-Smog-1.1.89RC-merged.bin`
- `096ba81bc03c5394e0de10efb8a00cc36006d4691a8d6d2bd5ceb2d54b8a3193`  `Display-320x480-1.4.48RC.bin`
- `d86ba8a9fd86ae4809128c5461b1c5810a268faf73641a57b1db42a95df981c1`  `Display-320x480-1.4.48RC-merged.bin`
- `f67941f8eaf6c4a009459e6913ec2749c79851aa8f313c8f3b1292d58790dc92`  `Display-ST7796-320x480-1.0.58RC.bin`
- `69759e0f5dac6279caf7008579055034f87cbd67a96600b17b84b0bd6dfe2a17`  `Display-ST7796-320x480-1.0.58RC-merged.bin`
- `0be161d1f055cce764a65a378a6860d1f4d1099bcd36a405b6efbbba3c0b30b9`  `Universal-RS232-1.0.85beta.bin`
- `325382706053dda814ee0c2fe6862cc42f982aaed392f2754632e5ca9b70f8ec`  `Universal-RS232-1.0.85beta-merged.bin`
- `128b0b2ac1eb5769f1241d1d3089d3070c937c74ff86a11bde54f7fcafe24faf`  `Modbus-RTU-1.0.72beta.bin`
- `0a1d02fea6254a144327cd472aa92cd371c19da555a5e5307a88613cb1e02830`  `Modbus-RTU-1.0.72beta-merged.bin`

## Update rules

- Never use a merged image in the web updater.
- Never flash an OTA package at address `0x0`.
- Display 320x480, Display 800x480 and Display ST7796 320x480 are different firmware targets.
- Display P4 800x480 requires the ELECROW PRE-V3 hardware/SDK profile; never use an S3 image on it.
- MCU-P4 PRE-V3 and MCU-P4 WIFI6-PoE-ETH V3.1+ use different silicon/board profiles; choose the exact board.
- The web updater rejects a file whose target or Ed25519 signature does not match the selected device.
