# Installation and Commissioning

[Handbook](README.md) | [Deutsch](../de/installation.md)

Applies to the [current firmware matrix](versions.md).
## Requirements
Use an MCU-S3 (16 MiB flash, 8 MiB OPI PSRAM), Waveshare MCU-P4 PRE-V3 (16 MiB release profile, 32 MiB PSRAM) or MCU-P4 PoE V3.1+ (32 MiB profile, 32 MiB PSRAM), at least one OFE module and an adequately rated supply. Both P4 profiles support 32 modules; S3 supports 16. Four distinct display firmware targets are included.
Read [hardware and pinouts](hardware.md) before wiring. Run only one MCU per OFE bus. The OFE bus is separate from local JBC, Weller and Modbus connections.
## First Installation
1. Back up existing settings and local files; safely disable attached outputs and equipment for testing.
2. Select the exact target in the [web flasher](https://icecube20.github.io/Open-Fume-Extractor/) using desktop Chrome/Edge. The browser and OS must support Web Serial.
3. Install the matching complete `*-merged.bin` at address `0x0` over USB. Fully erase when changing target family or partition layout; this removes settings and files.
4. Restart and check serial output at 115200 baud.
5. The normal signed `.bin` is for later OTA updates, not a complete address-`0x0` installation.
PRE-V3 MCU-P4, PoE MCU-P4 and the ELECROW P4 display are different targets. Flash capacity alone is not sufficient. See [versions](versions.md) and [updates](updates.md).
## Configure the MCU
| Setting | Factory value |
| --- | --- |
| Setup access point | `OpenFumeExtractor-XXXXXXXX` |
| AP password | `extractor123` |
| Web username | `admin` |
| Web password | `extractor123` |
1. Connect to the setup AP and open the MCU address shown.
2. Replace the web password when prompted. Setup then continues to the network page, including in the iPhone captive window. Open the IP directly in Safari if that window fails.
3. Configure WiFi and, on P4, Ethernet as needed. Use DHCP or a valid separate static configuration per interface.
4. Open the new IP or printed `.local` hostname. Do not retain factory credentials in service.
## Bus and Main Path
1. Connect A, B and GND as a line and terminate the two physical ends with 120 ohms each. Change wiring only with power removed.
2. Scan from Status or Bus Diagnostics and assign addresses if necessary. Check addresses and serial numbers.
3. Explicitly select the main input and output on Status. A new installation starts without a main input.
4. Test power, after-run, channel polarities and feedback. OFE-online does not prove that the attached device is connected.
5. Back up settings, module profiles and any custom audio files.
## Acceptance
Test start/stop, after-run, missing main inputs/outputs, disconnected local devices, persistence after restart, alarms, displays and HA/MQTT. Output settings must match the actual power/protection circuit. OFE is not a safety-rated shutdown system.
Continue with [MCU](mcu.md), [modules](modules.md), [displays](displays.md) and [diagnostics](diagnostics.md).
