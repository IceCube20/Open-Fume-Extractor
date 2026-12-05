# Firmware Files

Install a complete merged image with the [GitHub Pages web flasher](https://icecube20.github.io/Open-Fume-Extractor/).

Release tree generated: **2026-12-05**

The normal `.bin` files are Ed25519-signed OTA packages for the master web updater.
The `*-merged.bin` files are complete images for an initial USB flash at address `0x0`.

| Target | Version | Signature target | OTA file | Merged file |
|---|---:|---|---|---|
| OpenFumeExtractor-Master | `2.1.76RC` | `MASTER` | [download](../firmware/OpenFumeExtractor-Master/OpenFumeExtractor-Master-2.1.76RC.bin) | [download](../firmware/OpenFumeExtractor-Master/OpenFumeExtractor-Master-2.1.76RC-merged.bin) |
| OpenFumeExtractor-MCU-P4 | `2.1.76RC` | `MASTER` | [download](../firmware/OpenFumeExtractor-MCU-P4/OpenFumeExtractor-MCU-P4-2.1.76RC.bin) | [download](../firmware/OpenFumeExtractor-MCU-P4/OpenFumeExtractor-MCU-P4-2.1.76RC-merged.bin) |
| OpenFumeExtractor-MCU-P4-POE | `2.1.76RC` | `MASTER` | [download](../firmware/OpenFumeExtractor-MCU-P4-POE/OpenFumeExtractor-MCU-P4-POE-2.1.76RC.bin) | [download](../firmware/OpenFumeExtractor-MCU-P4-POE/OpenFumeExtractor-MCU-P4-POE-2.1.76RC-merged.bin) |
| JBC-FAE-Bus | `1.1.73RC` | `JBC_BUS` | [download](../firmware/JBC-FAE-Bus/JBC-FAE-Bus-1.1.73RC.bin) | [download](../firmware/JBC-FAE-Bus/JBC-FAE-Bus-1.1.73RC-merged.bin) |
| JBC-USB | `1.1.89RC` | `JBC_USB` | [download](../firmware/JBC-USB/JBC-USB-1.1.89RC.bin) | [download](../firmware/JBC-USB/JBC-USB-1.1.89RC-merged.bin) |
| Fan-IO | `1.1.83RC` | `FAN_IO` | [download](../firmware/Fan-IO/Fan-IO-1.1.83RC.bin) | [download](../firmware/Fan-IO/Fan-IO-1.1.83RC-merged.bin) |
| Fan-IO-Pro | `1.1.79RC` | `FAN_IO_PRO` | [download](../firmware/Fan-IO-Pro/Fan-IO-Pro-1.1.79RC.bin) | [download](../firmware/Fan-IO-Pro/Fan-IO-Pro-1.1.79RC-merged.bin) |
| Weller-Zero-Smog | `1.1.87RC` | `WELLER_ZERO_SMOG` | [download](../firmware/Weller-Zero-Smog/Weller-Zero-Smog-1.1.87RC.bin) | [download](../firmware/Weller-Zero-Smog/Weller-Zero-Smog-1.1.87RC-merged.bin) |
| Display-320x480 | `1.4.47RC` | `DISPLAY_320X480` | [download](../firmware/Display-320x480/Display-320x480-1.4.47RC.bin) | [download](../firmware/Display-320x480/Display-320x480-1.4.47RC-merged.bin) |
| Display-800x480 | `1.4.63RC` | `DISPLAY_800X480` | [download](../firmware/Display-800x480/Display-800x480-1.4.63RC.bin) | [download](../firmware/Display-800x480/Display-800x480-1.4.63RC-merged.bin) |
| Display-P4-800x480 | `1.0.26RC` | `DISPLAY_P4_800X480` | [download](../firmware/Display-P4-800x480/Display-P4-800x480-1.0.26RC.bin) | [download](../firmware/Display-P4-800x480/Display-P4-800x480-1.0.26RC-merged.bin) |
| Display-ST7796-320x480 | `1.0.57RC` | `DISPLAY_ST7796_320X480` | [download](../firmware/Display-ST7796-320x480/Display-ST7796-320x480-1.0.57RC.bin) | [download](../firmware/Display-ST7796-320x480/Display-ST7796-320x480-1.0.57RC-merged.bin) |
| Universal-RS232 | `1.0.83beta` | `UNIVERSAL_RS232` | [download](../firmware/Universal-RS232/Universal-RS232-1.0.83beta.bin) | [download](../firmware/Universal-RS232/Universal-RS232-1.0.83beta-merged.bin) |
| Modbus-RTU | `1.0.70beta` | `MODBUS_RTU` | [download](../firmware/Modbus-RTU/Modbus-RTU-1.0.70beta.bin) | [download](../firmware/Modbus-RTU/Modbus-RTU-1.0.70beta-merged.bin) |

## SHA-256 checksums

- `a58c94def0118bd081e5cfb4d111232fb7e03db5fbbded9c3497107f30b40862`  `OpenFumeExtractor-Master-2.1.76RC.bin`
- `14ddb7193d6ed65109e4d9fa2e4e0cf8db8f83f456cdc74b009ffc31b181786a`  `OpenFumeExtractor-Master-2.1.76RC-merged.bin`
- `f70af65429064ff4b6185376f4c5f6a6a6e2926db110f6447b111e5a78e587f5`  `OpenFumeExtractor-MCU-P4-2.1.76RC.bin`
- `9d304f6505fc280407012885e8d625b0f021f7b9cbadd98603537ea585b600d5`  `OpenFumeExtractor-MCU-P4-2.1.76RC-merged.bin`
- `47a0c89ecf3c0bc3f0f195ea7c1d6befeab7c62235a12bc82927fa7b5c6b7404`  `OpenFumeExtractor-MCU-P4-POE-2.1.76RC.bin`
- `c195c3b8ace64ba28e6b5fd96dee71ffbb8a0a498021f77d0e2d8b7dfd436bed`  `OpenFumeExtractor-MCU-P4-POE-2.1.76RC-merged.bin`
- `6dea7f3ee9b92245d691505530f431749bf815d8988d528d1f5281b908091493`  `JBC-FAE-Bus-1.1.73RC.bin`
- `e3e93480cf7b931b8f603fcd247fb32c5d53d8f86ec0b3ae33ca64ab32785b3b`  `JBC-FAE-Bus-1.1.73RC-merged.bin`
- `0a39fd7e545963b9d4d8d8d849cbd895b27a688c2328990fee36218554ef780d`  `JBC-USB-1.1.89RC.bin`
- `311cbb93df7f96bb0fb7672460d6c6d64de3ae3a04dd691264af90b1fcc032ca`  `JBC-USB-1.1.89RC-merged.bin`
- `ee85ef84163c68b44244002f15571863ea8fcfc69dbb13b08f337dc3d63315bf`  `Fan-IO-1.1.83RC.bin`
- `ee287f55b5043424c0b49e3e615ebb046fb7d7d22111f65e208c728fc00434e8`  `Fan-IO-1.1.83RC-merged.bin`
- `7d7ec3bac436cfecfb5178f4bb323417b9358b1b6020b24dede8d1aab6412de7`  `Fan-IO-Pro-1.1.79RC.bin`
- `2be4f092b15c6a93bfe3a0e1973105a6a0ffe3a13a6a049db0b7c04f5d08c8cf`  `Fan-IO-Pro-1.1.79RC-merged.bin`
- `f4e6157f293036e6f8f943540a36a2a76bbfcfd6eb87bc4c3dc82dfda637d8ee`  `Weller-Zero-Smog-1.1.87RC.bin`
- `4ca1452db6f43bf300ad82695f7722bf34780b317ff920100262cdfb54f3c85f`  `Weller-Zero-Smog-1.1.87RC-merged.bin`
- `4bf391e4852c40d90a5d6903a7076a5c9ed78d114d2b1d5834f2b50abb9e89db`  `Display-320x480-1.4.47RC.bin`
- `acd141e04ecbfe01f432fa598c4310005c61dfe24a829789a5f0b04a19ce07a1`  `Display-320x480-1.4.47RC-merged.bin`
- `10f7184b670fe4c5c4b78424aa9b8793bee95f58ed601049320fff0fa3e24e7a`  `Display-800x480-1.4.63RC.bin`
- `257447f5ee59df36ad36b24ea30735e8a041330c48f1537edc2828a78735ba48`  `Display-800x480-1.4.63RC-merged.bin`
- `cfb71db91c094c3f5b044c21efb8acbbdd05df97869adaae7318ecebcf207945`  `Display-P4-800x480-1.0.26RC.bin`
- `3382432bea57754f1988340a44e4a514e4a8eb09bbba264fa5790c916db972ce`  `Display-P4-800x480-1.0.26RC-merged.bin`
- `2b877422ae15b9c37a2f05b87ff97fa8e01ef219d2fa353eaee09a68090f0e80`  `Display-ST7796-320x480-1.0.57RC.bin`
- `6b5a85ecbea3a22a14be91b16df0eaba73867653bec08bc3b2831f2596e66ccf`  `Display-ST7796-320x480-1.0.57RC-merged.bin`
- `71bc1bd27e14765e90936cb7e3e6fa7526eceaa67776aafe993659b4e3c6b185`  `Universal-RS232-1.0.83beta.bin`
- `1dcc2d5006ee7d57cd7226978c1a6f7129613ce7cf1c2967f0ccd7fd27e5d7d0`  `Universal-RS232-1.0.83beta-merged.bin`
- `1cd5db7cfef73ad2ed19080519e26b881647aa1d6167426522a3ff8a937783ca`  `Modbus-RTU-1.0.70beta.bin`
- `c27889a5799a78f78f1e8bee8a7b3e8855a03eb88bfda1e48cfc6ecf7a844fe4`  `Modbus-RTU-1.0.70beta-merged.bin`

## Update rules

- Never use a merged image in the web updater.
- Never flash an OTA package at address `0x0`.
- Display 320x480, Display 800x480 and Display ST7796 320x480 are different firmware targets.
- Display P4 800x480 requires the ELECROW PRE-V3 hardware/SDK profile; never use an S3 image on it.
- MCU-P4 PRE-V3 and MCU-P4 WIFI6-PoE-ETH V3.1+ use different silicon/board profiles; choose the exact board.
- The web updater rejects a file whose target or Ed25519 signature does not match the selected device.
