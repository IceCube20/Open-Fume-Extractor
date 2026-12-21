# Building Firmware from Source

[Handbook](README.md) | [Deutsch](../de/building.md)

Applies to the [current firmware matrix](versions.md).
## Select a Reproducible Revision
Use the [version matrix](versions.md) and release tag. Source versions and built release files are different: editing a version macro does not create a new image. Keep build artifacts, SDK archives, flash dumps and private keys out of the public repository.
Tested baseline: Arduino IDE 2.x; Arduino-ESP32 3.3.12 for MCU/standard targets and 3.2.0 with the pinned high-performance SDK for S3 RGB. Current displays use LVGL 9.6.1; reviewed 9.6.0 is also accepted for RGB. GFX Library for Arduino 1.6.9, Adafruit NeoPixel 1.15.5 and PubSubClient3 3.3.0 match documented release builds. These are tested versions, not claims about latest upstream releases.
## Sketches and Profiles
Open matching sketches directly in `OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3`, `OpenFumeExtractorMCU_P4`, `OpenFumeExtractorMCU_P4_POE` or `Module/<target>`, using the same-named main `.ino`. See [source reference](reference.md).
S3 uses 16 MiB flash, OPI PSRAM, its included `partitions.csv` and the real 5242880-byte OTA bound. P4 MCUs use separate PRE-V3/PoE SDK/revision branches and 16/32-MiB tables. Do not copy an S3 table into a P4 profile.
MCU-S3 is the common application source for prepared P4 MCUs. `python tools/boards/prepare_master_p4.py --check` and `--poe --check` verify derivations. Generate without Check only after reviewing local changes; private configuration is excluded.
## Display SDKs
S3 RGB requires 64-byte DCache and PSRAM XIP. `tools/build_display_800x480_high_perf.ps1` and `tools/install_display_800x480_arduino.ps1` prepare a pinned separate SDK/board installation. Restart Arduino IDE afterward and select the OFE RGB board.
P4 RGB has its own ELECROW PRE-V3 [high-performance SDK builder](../../tools/boards/p4_high_perf_sdk/README.md) and `tools/install_display_p4_arduino.ps1`. The installer does not substitute an arbitrary download for a missing SDK. Retain the reviewed software/PPA profile and confirmed render settings.
QSPI and ST7796 are separate standard display targets; do not interchange their GPIO/transfer paths with RGB. Do not use unreviewed LVGL, PSRAM or flash clocks.
## Community and Developer
`tools/build_community_release.ps1` builds all three community MCUs from separate credential-free snapshots and exports, but does not flash. Private Developer builds are not public downloads.
Keep local board/developer configuration separate from public examples. Build switches are in `src/MasterBuildConfig.h`; HTTPS remains off by default. Never commit secrets by editing a public example template.
## Export and Signing
Arduino exports application, bootloader, partition and applicable merged files. Public normal OTA files additionally receive the approved signature. A self-built image needs a device-trusted signing key for routine OTA; USB flashing remains the direct installation path.
`python tools/ofe_firmware_sign.py --help` documents the existing signing utility. Manage your own key separately; the project's private release key is not supplied.
## Before Publication
Verify source/build version, freshness, architecture, P4 app/bootloader revision bounds and actual merged partition table. The app must fit both OTA slots and be byte-identical at `0x10000` in the merge.
Run targeted `tools/tests` regressions and applicable MCU/module/display SDK checks. Package, sign and verify only afterward. Passing host/syntax tests does not replace hardware testing.
