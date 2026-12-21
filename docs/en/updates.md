# Firmware and C6 Updates

[Handbook](README.md) | [Deutsch](../de/updates.md)

Applies to the [current firmware matrix](versions.md).
## Choose the Correct File
Current targets/versions are in the [matrix](versions.md), downloads in the [firmware catalogue](../FIRMWARE.md). Use a normal signed `.bin` for OTA and a complete `*-merged.bin` only for full USB installation at `0x0`.
Back up first. MCU-S3/P4 are checked against ESP image headers, chip and revision. PRE-V3 P4 and PoE V3 are not interchangeable; release app and bootloader bounds are 1..199 for PRE-V3 and 301..399 for PoE. Developer mode is not a substitute for compatible hardware.
## MCU and Module Procedure
1. Open Updates and explicitly select the module target when applicable.
2. Choose a browser file or P4 Install from USB/SD.
3. Check detected type/version and confirm installation separately.
4. Keep power and transport stable. Module OTA uses RS485 or the authenticated WiFi tunnel for paired displays.
5. Wait for completion/restart and verify the new version and online state.
Cancel intentionally once and wait for the busy state to clear. After a browser reload, inspect actual state before starting again. Recover an unbootable target with its matching complete USB image.
## MCU-S3 Partition Migration
The 5-MiB layout has OTA slots at `0x10000` and `0x510000`, each `0x500000` bytes. NVS/LittleFS moved relative to the old layout.
If the old table remains installed, back up settings/files, fully erase, USB-flash the matching merged image and verify/restore backups. App OTA does not install a new table. Version alone does not prove the layout. Already-migrated devices do not repeat this step.
## C6 Host Driver Versus Radio Firmware
Only P4 MCUs provide this MCU updater. ESP-Hosted in MCU identifies the host library; C6 firmware identifies the radio image. They do not universally need equal numbers, but use mismatched versions only with a matching approval.
The OFE catalogue selects by board, host SDK and exact image. Published Arduino 3.3.12 / IDF 5.5.5 / Hosted 2.12.13 profiles have:
| Board profile | approved C6 version |
| --- | --- |
| Waveshare PRE-V3 | 2.12.13 |
| general Waveshare PoE V3 | 2.12.13 |
| explicitly tested PoE V3.2 / 32-MiB profile | 2.13.1 plus its appropriately filtered baseline |
The device-matching [catalogue](../../updates/hosted-c6-v2.json) is authoritative, not an arbitrary higher upstream number.
## Safe C6 Procedure
Use Ethernet, back up configuration and establish a working recovery path first. Download and verify image size/hash/chip, then explicitly start. WiFi/Bluetooth are interrupted and the MCU restarts afterward.
Version probing needs a functioning transport and supported RPC replies. `C6_UNAVAILABLE` or an empty version does not alone establish failed hardware; inspect startup logs and transport state. A P4 cannot universally rescue an unresponsive C6 through SDIO.
Private developer mode offers controlled Espressif test versions and rollback. An upstream discovery is not automatic OFE approval. Unknown versions/legacy SDIO recovery require explicit confirmation and a verified direct recovery path. The [standalone C6 LAN flasher](../../OpenFumeExtractorMaster/C6_Update_P4_Waveshare_LAN/README.md) is a temporary separate application, not normal MCU firmware.
## Approval Workflow
The upstream watcher announces candidate images for review. It does not update approvals or devices automatically. Board-specific WiFi, Bluetooth, LAN, update/recovery and provenance/hash checks precede any new approval.
