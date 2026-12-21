> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# P4 USB / SD File Browser - 2.1.66RC

## Scope

The Waveshare Module DEV KIT PRE-V3 and WIFI6-PoE-ETH V3.1+ MCU profiles
include the onboard microSD socket in the existing file browser. MCU-S3 does
not gain an SD or USB host feature. Hardware acceptance on both P4 carriers
is required before declaring the SD implementation owner-tested.

New builds continue to default to **HTTP** (`OFE_WEB_HTTPS_ENABLE=0`). HTTPS
remains an explicit experimental build option, not an automatic fallback.
The independent MQTT TLS setting is unchanged.

## Operation

- Open **USB / SD** or the storage icon, then choose the intended drive.
- Up to four USB mass-storage devices and one onboard SD card can be listed.
  Only one drive is the active file-operation target. The SD filesystem may
  remain mounted while a USB device is selected; this does not redirect writes.
- Folders, upload/download, rename/move, empty-folder deletion, selected export
  destinations and file pickers are shared between USB and SD.
- MCU, module and C6 firmware pickers use the same existing validation and
  confirmation flow. Selecting a file never starts an update by itself.
- Use a backed-up FAT32 card for first tests. No automatic formatting is allowed.
  Cards/filesystems outside the installed SDK's support fail to mount unchanged.
- Card discovery is retried every ten seconds while idle. Health checks run at
  most once per second while idle, not during a retained file transfer.
- Use **Eject** before removal. An ejected card stays unmounted until explicitly
  selected again. Do not hot-unplug during reads or writes. The socket does not
  provide a firmware-used card-detect signal; removal is detected by communication
  failure, not guaranteed instant physical detection.

## Wiring and Isolation

Both carriers use SDMMC **slot 0** at 20 MHz / four bits, distinct from C6 SDIO
slot 1. CLK is GPIO43, CMD GPIO44, D0..D3 GPIO39..42. GPIO45 is the active-low
card-power switch. SD-related IO power uses LDO channel 4. These pins are reserved
against external status-LED/RS485 reassignment in both P4 profiles.

Sources: [Module DEV KIT schematic](https://files.waveshare.com/wiki/ESP32-P4-Module-DEV-KIT/ESP32-P4-Module-DEV-KIT.pdf),
[WIFI6-PoE-ETH schematic](https://files.waveshare.com/wiki/ESP32-P4-WIFI6-POE-ETH/ESP32-P4-WIFI6-POE-ETH-Schematic.pdf).

USB operations use `/usb`, SD operations `/sd`; clients continue to use the
existing authenticated `/usb/...` endpoints. Drive index, instance and listing
generation bind requests to the chosen medium. Replacement media get a new
instance; failed requests never fall back to another drive. Filesystem work
stays in the low-priority storage worker, with bounded 8 KiB streaming chunks,
temporary uploads, no overwrite and the existing signed 32-bit VFS size limit.

## Acceptance Checklist

Local verification: 457 MCU Python tests pass (one skipped), the extracted
production USB/SD worker and file-manager native suites pass, and the actual
SD adapter passes native fault-injection tests for PRE-V3, PoE and label-disabled
configurations. Installed SDK header checks pass. Eight Edge browser cases cover
German/English at 320/1440 pixels, including import/export pickers and SD errors.
These are local test results, not SD-card hardware acceptance.

Both local `2.1.66RC-Developer` HTTP images compile and match the final source
snapshots, chip/revision range and 5,242,880-byte OTA slots. The PoE image is
3,975,872 bytes; PRE-V3 is 3,973,456 bytes. Signed local packages carry the
`HTTP-SD-TEST` suffix in `Master und Modul Firmwares Signiert Develope`.
No board was flashed and no release was published during this change.

Local regression tests cover SD-only discovery, metadata, write/read identity,
USB/SD path isolation, stale generations/instances, eject/remount and removal
without fallback. SDK compilation and native tests cannot prove real card power,
signal quality, filesystem durability or simultaneous WLAN/Bluetooth operation.

On each board: start with SD only, write and download a file and compare bytes;
repeat with USB attached and switch drives; test folders and export destinations;
select a firmware without installing and verify target detection; eject/remount;
test WLAN scan/connect, Bluetooth, Ethernet and RS485 with the card mounted.
Do not remove a card during a real firmware update or use the only copy of data.
