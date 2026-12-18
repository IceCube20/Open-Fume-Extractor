# Firmware Files

Install a complete merged image with the [GitHub Pages web flasher](https://icecube20.github.io/Open-Fume-Extractor/).

Release tree generated: **2026-12-18**

The normal `.bin` files are Ed25519-signed OTA packages for the MCU web updater.
The `*-merged.bin` files are complete images for an initial USB flash at address `0x0`.

MCU-S3 and MCU-P4 retain the internal signature target `MASTER` and existing
download filenames for update compatibility. These are not device display names.

| Target | Version | Signature target | OTA file | Merged file |
|---|---:|---|---|---|
| MCU-S3 | `2.1.91RC` | `MASTER` | [download](../firmware/OpenFumeExtractor-Master/OpenFumeExtractor-Master-2.1.91RC.bin) | [download](../firmware/OpenFumeExtractor-Master/OpenFumeExtractor-Master-2.1.91RC-merged.bin) |
| MCU-P4 PRE-V3 | `2.1.91RC` | `MASTER` | [download](../firmware/OpenFumeExtractor-MCU-P4/OpenFumeExtractor-MCU-P4-2.1.91RC.bin) | [download](../firmware/OpenFumeExtractor-MCU-P4/OpenFumeExtractor-MCU-P4-2.1.91RC-merged.bin) |
| MCU-P4 PoE V3.1+ | `2.1.91RC` | `MASTER` | [download](../firmware/OpenFumeExtractor-MCU-P4-POE/OpenFumeExtractor-MCU-P4-POE-2.1.91RC.bin) | [download](../firmware/OpenFumeExtractor-MCU-P4-POE/OpenFumeExtractor-MCU-P4-POE-2.1.91RC-merged.bin) |
| JBC-FAE-Bus | `1.1.76RC` | `JBC_BUS` | [download](../firmware/JBC-FAE-Bus/JBC-FAE-Bus-1.1.76RC.bin) | [download](../firmware/JBC-FAE-Bus/JBC-FAE-Bus-1.1.76RC-merged.bin) |
| JBC-USB | `1.1.92RC` | `JBC_USB` | [download](../firmware/JBC-USB/JBC-USB-1.1.92RC.bin) | [download](../firmware/JBC-USB/JBC-USB-1.1.92RC-merged.bin) |
| Fan-IO | `1.1.86RC` | `FAN_IO` | [download](../firmware/Fan-IO/Fan-IO-1.1.86RC.bin) | [download](../firmware/Fan-IO/Fan-IO-1.1.86RC-merged.bin) |
| Fan-IO-Pro | `1.1.82RC` | `FAN_IO_PRO` | [download](../firmware/Fan-IO-Pro/Fan-IO-Pro-1.1.82RC.bin) | [download](../firmware/Fan-IO-Pro/Fan-IO-Pro-1.1.82RC-merged.bin) |
| Weller-Zero-Smog | `1.1.90RC` | `WELLER_ZERO_SMOG` | [download](../firmware/Weller-Zero-Smog/Weller-Zero-Smog-1.1.90RC.bin) | [download](../firmware/Weller-Zero-Smog/Weller-Zero-Smog-1.1.90RC-merged.bin) |
| Display-320x480 | `1.4.58RC` | `DISPLAY_320X480` | [download](../firmware/Display-320x480/Display-320x480-1.4.58RC.bin) | [download](../firmware/Display-320x480/Display-320x480-1.4.58RC-merged.bin) |
| Display-800x480 | `1.4.88RC` | `DISPLAY_800X480` | [download](../firmware/Display-800x480/Display-800x480-1.4.88RC.bin) | [download](../firmware/Display-800x480/Display-800x480-1.4.88RC-merged.bin) |
| Display-P4-800x480 | `1.0.48RC` | `DISPLAY_P4_800X480` | [download](../firmware/Display-P4-800x480/Display-P4-800x480-1.0.48RC.bin) | [download](../firmware/Display-P4-800x480/Display-P4-800x480-1.0.48RC-merged.bin) |
| Display-ST7796-320x480 | `1.0.68RC` | `DISPLAY_ST7796_320X480` | [download](../firmware/Display-ST7796-320x480/Display-ST7796-320x480-1.0.68RC.bin) | [download](../firmware/Display-ST7796-320x480/Display-ST7796-320x480-1.0.68RC-merged.bin) |
| Universal-RS232 | `1.0.86beta` | `UNIVERSAL_RS232` | [download](../firmware/Universal-RS232/Universal-RS232-1.0.86beta.bin) | [download](../firmware/Universal-RS232/Universal-RS232-1.0.86beta-merged.bin) |
| Modbus-RTU | `1.0.73beta` | `MODBUS_RTU` | [download](../firmware/Modbus-RTU/Modbus-RTU-1.0.73beta.bin) | [download](../firmware/Modbus-RTU/Modbus-RTU-1.0.73beta-merged.bin) |

## SHA-256 checksums

- `1d72f3884b0337edbe415e4b6f88602ddb60d5167fdc578e4f2b1763fadaeded`  `OpenFumeExtractor-Master-2.1.91RC.bin`
- `78b12681022965f8daf16ca17d1cb53f7fbc88111a37920b6aefe67ec7ad82dd`  `OpenFumeExtractor-Master-2.1.91RC-merged.bin`
- `0fc8d50e8b4efb77d55a4603355e640de7c5b350413f13e3eb2176a9565699a6`  `OpenFumeExtractor-MCU-P4-2.1.91RC.bin`
- `29b8792224f6b3b5e1940aac4f0550f59180d41d24022cb4ab02b6cfdbd32564`  `OpenFumeExtractor-MCU-P4-2.1.91RC-merged.bin`
- `bbf754eca4e5b77a248f29d7f289841ad8023d845d2b58af035f39644448bd92`  `OpenFumeExtractor-MCU-P4-POE-2.1.91RC.bin`
- `da7e20797ff808eb5cdfb760e1938fb8a3177d16f24b165f626e7904300ae991`  `OpenFumeExtractor-MCU-P4-POE-2.1.91RC-merged.bin`
- `14c8d0cd102179c787d6418bbb0bde0b014cfa5030439a22d2222ea82e8bae4f`  `JBC-FAE-Bus-1.1.76RC.bin`
- `3216196a47dcd4a20a46336e95918b4842a09f1135006a5c8a2e499dc2879e07`  `JBC-FAE-Bus-1.1.76RC-merged.bin`
- `e60eeec082d946d516e5f769a6937f8bb0b1ff46a43f4684b2d65fc5c0a38e98`  `JBC-USB-1.1.92RC.bin`
- `1d1dd62d3cf9bf0f12c52754d3643eae753e52dfb7867d643e9ec3dce16ec416`  `JBC-USB-1.1.92RC-merged.bin`
- `58edfb1f8d0babe02b392232b473288489080caf7056d0f34efce9fe9d3728f5`  `Fan-IO-1.1.86RC.bin`
- `4e00ed665bdf7ab3194ad2d987d8890e7191acfc3cbbd35d43ef0bc5509abfba`  `Fan-IO-1.1.86RC-merged.bin`
- `0893ef30c8a39645362d6d2baaaa34106f8aee25aeb56c9b395234404033c2de`  `Fan-IO-Pro-1.1.82RC.bin`
- `3a1172f359b9e501ade37fada101d5df74ec296cfebbe91222802f866251164c`  `Fan-IO-Pro-1.1.82RC-merged.bin`
- `584f157a1c028517ee14092600d8ed30ee8e30421c477d52b11dfda0129dbbd2`  `Weller-Zero-Smog-1.1.90RC.bin`
- `39026e8d1cdca655ee31d0fa51dcde84ab78a6c59a38ccd5e9e4bd959af2ab52`  `Weller-Zero-Smog-1.1.90RC-merged.bin`
- `6768f612d268ef6ca230f9af2526b5b87171c530f15af1e261382437177992ef`  `Display-320x480-1.4.58RC.bin`
- `05253083baae10605c0d77e18851da2fa8da401ae1d6e190f60bd3418ee304cf`  `Display-320x480-1.4.58RC-merged.bin`
- `53f5ec7342e9d161324921868cef5645a74bbde35c04a44cab3c747e75b2441a`  `Display-800x480-1.4.88RC.bin`
- `c44312311a83784d706fca733f758daa53442fcf5f56cba5d3f60bc0984ea93a`  `Display-800x480-1.4.88RC-merged.bin`
- `9ec6e6f7b37d6846901284ab0995fa2463e367796f8592eb3ca08f96cbfbba19`  `Display-P4-800x480-1.0.48RC.bin`
- `10220061f8b68aa97472283a31cea3b1942e4c8cadd3d08239ac20d0868c82fe`  `Display-P4-800x480-1.0.48RC-merged.bin`
- `c9675c1981f3cadb23789ce20aa9c4a56ed7fc309df6d8672949155f4f341138`  `Display-ST7796-320x480-1.0.68RC.bin`
- `123a05473762ecf3b61ebc9f833fd741cb178fc99ee2f436ba2f71f0d9a5519a`  `Display-ST7796-320x480-1.0.68RC-merged.bin`
- `8349cbd96d036dcbcc4d2102aafafd02ce366ae3011209fb4f17371b478c6018`  `Universal-RS232-1.0.86beta.bin`
- `8d604ea385701541f81214f96b607a726988173f4d3b2db6bd0fa204940eac7a`  `Universal-RS232-1.0.86beta-merged.bin`
- `d45adf609593564addaf5a1b088eafebdebfe5aeae78e3fb4b0c4d4b3fc5db33`  `Modbus-RTU-1.0.73beta.bin`
- `f0d27a30c28725922e85e7ffa3a1969013a1793ff39fc7c5f7fc29ae9e1a5d3c`  `Modbus-RTU-1.0.73beta-merged.bin`

## Update rules

- Never use a merged image in the web updater.
- Never flash an OTA package at address `0x0`.
- Display 320x480, Display 800x480 and Display ST7796 320x480 are different firmware targets.
- Display P4 800x480 requires the ELECROW PRE-V3 hardware/SDK profile; never use an S3 image on it.
- MCU-P4 PRE-V3 and MCU-P4 WIFI6-PoE-ETH V3.1+ use different silicon/board profiles; choose the exact board.
- The web updater rejects a file whose target or Ed25519 signature does not match the selected device.
