# Open Fume Extractor

Open Fume Extractor is a modular fume-extraction controller built around an
MCU-S3 or MCU-P4, a 250 kbaud OFE RS485 bus, interchangeable interface modules,
four display variants, a web interface and Home Assistant integration through
MQTT or a direct local connection without a broker.

This repository contains the complete project source, ready-to-flash firmware
images, a browser-based USB flasher and English end-user documentation.

## Project Preview

[![MCU-P4 web interface with live system and extraction status](docs/images/mcu-web-status.png)](docs/PROJECT-GALLERY.md)

[Logic Designer](docs/PROJECT-GALLERY.md#logic-designer) and
[Home Assistant dashboard](docs/PROJECT-GALLERY.md#home-assistant) views are in the
[project gallery](docs/PROJECT-GALLERY.md).
The gallery also includes [full video demos and cropped display photos](docs/PROJECT-GALLERY.md#display-photos).

## Start here

1. Open the [browser-based USB flasher](https://icecube20.github.io/Open-Fume-Extractor/) in desktop Chrome or Edge.
2. Read [Installation](docs/INSTALLATION.md).
3. Check the [hardware pinout](docs/PINOUT.md) before wiring anything.
4. Select the exact target in the [firmware index](docs/FIRMWARE.md).
5. Use `*-merged.bin` for an initial USB flash at address `0x0`.
6. Use the matching normal `.bin` for signed web or bus updates.

**MCU-S3 upgrade warning:** the new two-5-MiB-slot layout needs a one-time
full-erase USB installation when migrating from the old layout. Back up settings
and local files first; app OTA does not update the partition table. Read the
[migration guide](docs/MCU-S3-5MiB-OTA-2.1.98RC.md).

## Documentation

- [2.2.1 RC release notes / Release-Hinweise](docs/RELEASE-2.2.1RC.md)
- [Scrollable display alarms and matching screensaver totals](docs/Display-Alarm-List-2.2.1RC.md)
- [MCU-S3: 5 MiB OTA slots and USB migration](docs/MCU-S3-5MiB-OTA-2.1.98RC.md)
- [iPhone captive setup and protected login](docs/MCU-Captive-Setup-2.1.99RC.md)
- [Current firmware versions and downloads](docs/FIRMWARE.md)
- [RGB displays and LVGL 9.6.1 compatibility](docs/Display-LVGL-9.6.1.md)
- [Display orientation without reboot](docs/Display-Orientation.md)
- [Fan/IO configurable minimum RPM](docs/FANIO_RPM_MONITORING.md)
- [RGB render defaults](docs/Display-Render-Profiles.md)
- [OFE Sound Editor: open in browser](https://icecube20.github.io/Open-Fume-Extractor/tools/sound-editor/) / [portable ZIP](tools/OFE-Sound-Editor.zip)
- [P4 audio and custom sounds](docs/MCU-Audio-Import-2.1.79RC.md)
- [Module location and display popups](docs/Module-Locate-2.1.81RC.md)
- [Connection monitoring and EVT](docs/Connection-Monitor-EVT-2.1.80RC.md)
- [UID-based RS485 discovery](docs/UID-Discovery-2.1.74RC.md)
- [Module diagnostics and Eco behavior](docs/MCU-Diagnostics-Eco-2.1.76RC.md)
- [Waveshare MCU-P4 PoE V3.1+ / V3.2](docs/MCU-P4-PoE-V3.md)
- [Standalone C6 LAN/SDIO recovery tool](OpenFumeExtractorMaster/C6_Update_P4_Waveshare_LAN/README.md)

- [Installation and first commissioning](docs/INSTALLATION.md)
- [MCU setup and configuration](docs/MASTER.md)
- [System signals, routing and Boolean logic](docs/System-Automation.md)
- [Module setup and configuration](docs/MODULES.md)
- [Operation and diagnostics](docs/OPERATION.md)
- [Current web interface, themes and Logic Designer](docs/WEB-INTERFACE.md)
- [P4 USB file manager, imports and exports](docs/USB.md)
- [Fan/IO addressable LED output walkthrough](docs/FANIO_LED_OUTPUTS.md)
- [Board-specific C6 approvals, updates and recovery](docs/Hosted-C6-Catalog.md)
- [Hardware and pinout](docs/PINOUT.md)
- [Firmware files, versions and checksums](docs/FIRMWARE.md)
- [Building from source](docs/BUILDING.md)
- [Universal RS232 and Modbus RTU Profile Builder](docs/PROFILE-BUILDER.md)
- [Display RS485/WiFi operation](docs/DISPLAYS.md)
- [Troubleshooting](docs/TROUBLESHOOTING.md)
- [Native Home Assistant integration, HACS installation and dashboard cards](https://github.com/IceCube20/Open-Fume-Extractor-Home-Assistant)
- [GitHub Pages web flasher setup](docs/GITHUB-PAGES.md)

## Home Assistant via HACS

Add [the dedicated integration repository](https://github.com/IceCube20/Open-Fume-Extractor-Home-Assistant)
as a **Custom repository** in HACS, category **Integration**. Download it,
restart Home Assistant, then add **Open Fume Extractor** under Devices & services.
Use the MCU address and its web login; no MQTT broker is required.
Existing manual installations can switch to HACS without deleting their
integration configuration. This is a custom repository, not a default HACS listing.
From integration 0.1.0rc25, dashboard resources are registered and versioned
automatically in normal Lovelace UI/storage mode. Restart HA and fully reload
the browser/app after updating; YAML resources remain user-managed.
From integration 0.1.29RC, an optional Open Fume Extractor community dashboard
automatically follows the MCU's module inventory. Create it once under
Settings > Dashboards > Add dashboard > Community dashboards. Existing
dashboards are not changed.

## Source layout

- [MCU-S3 firmware](OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/)
- [MCU-P4 PRE-V3 firmware](OpenFumeExtractorMaster/OpenFumeExtractorMCU_P4/)
- [MCU-P4 PoE V3 firmware](OpenFumeExtractorMaster/OpenFumeExtractorMCU_P4_POE/)
- `Module/` - all RS485 module and display firmware sketches
- `profiles/` - example Universal RS232 and Modbus RTU profiles
- `examples/` - hardware and protocol examples
- `tools/` - build, verification and firmware-signing utilities
- `firmware/` - signed OTA packages and complete merged USB images
- `flasher/` - firmware catalog and ESP Web Tools manifests

## Main features

- persistent module inventory with automatic address assignment
- JBC-compatible FAE bus and USB station monitoring/control
- Fan/IO, Fan/IO Pro and Weller Zero Smog outputs
- profile-driven Universal RS232 and Modbus RTU bridges with up to 32 entities
- main input/output routing, after-run power and graphical Boolean logic
- bilingual web UI and displays
- Home Assistant MQTT Discovery with TLS support
- Native Home Assistant integration with configurable 0.5-60 second polling,
  dynamic module entities, OFE/EVT indicators and dashboard cards
- Ed25519-signed MCU and module firmware updates
- AXS15231B 320x480, ST7796 320x480 and RGB 800x480 displays with
  RS485/WiFi failover and wireless OTA

## License

Original Open Fume Extractor source code is licensed under
[GPL-3.0-or-later](LICENSE). Third-party components retain their own licenses;
see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and `LICENSES/`.

The private firmware-signing key is intentionally not published. It is not
required to inspect, modify or build the source. Community builds may use their
own signing key or the developer update path on hardware they control.

## Compatibility and trademarks

This is an independent community project. JBC and other referenced product
names belong to their respective owners and are used only to describe
compatibility. The project is not affiliated with or endorsed by JBC Soldering
S.L. No proprietary JBC firmware, DLL, source code, logo or documentation is
distributed. See [TRADEMARKS.md](TRADEMARKS.md).

## Safety

The firmware and pinout describe 3.3 V logic and low-voltage controller wiring.
They are not a certified mains or motor-power design. Use suitable fusing,
isolation, level shifting, flyback/overvoltage protection and an enclosure for
the actual load. Never connect RS232 voltage levels directly to an ESP32 GPIO.
