# Open Fume Extractor: English Handbook

[Deutsch](../de/README.md) | [Documentation selection](../README.md) | [Project gallery](../PROJECT-GALLERY.md)

[Interactive browser demo: MCU web UI and display](https://icecube20.github.io/Open-Fume-Extractor/demo/) · [Scope and limitations](../../demo/README.md)

This handbook covers MCU **2.2.9RC** and the associated module/display versions in the [firmware matrix](versions.md). The native Home Assistant integration follows its own version cycle. Features depend on the exact board, module and profile.

## Start Here

1. [Identify hardware and check pinouts](hardware.md).
2. Complete [initial installation and networking](installation.md).
3. [Discover modules and select the signal path](mcu.md), then test real inputs/outputs.
4. [Verify alarms and feedback](diagnostics.md) before leaving automations enabled.

**MCU-S3:** Migrating from the old layout to two 5 MiB OTA slots requires backups, full erase and USB installation. Ordinary app OTA does not change the partition table. Already migrated devices do not need another full erase.

## Chapters

- [Installation and First Start](installation.md)
- [Hardware and Pinouts](hardware.md)
- [MCU Operation and Networking](mcu.md)
- [Modules and Device Interfaces](modules.md)
- [Displays, Orientation and Alarms](displays.md)
- [Routing and Logic Designer](automation.md)
- [Fan/IO: GPIO, RPM and LEDs](fan-io.md)
- [Universal RS232 / Modbus Profiles](profiles.md)
- [Home Assistant and MQTT](home-assistant.md)
- [USB and SD](storage.md)
- [Audio and Custom Sounds](audio.md)
- [Firmware and C6 Updates](updates.md)
- [Building Firmware](building.md)
- [Alarms and Troubleshooting](diagnostics.md)
- [CLI, Reset and Crash Diagnostics](node-crash-diagnostics.md)
- [Security, HTTPS and TLS](security.md)
- [OFE Bus and Local Interfaces](bus.md)
- [Developer and Source Reference](reference.md)
- [Current Firmware Matrix](versions.md)

## Versions and Downloads

Diagnostics: [Node CLI and dedicated MCU CLI tab](../Node-CLI.md).
Available locally and through the MCU for all seven bus modules and four displays.
The current firmware includes `resetinfo`, `faults` and `crash download`. The [OFE Crash Viewer](../../tools/crash-report-viewer/README.en.md) analyzes downloaded core dumps locally using the matching ELF.

The [firmware matrix](versions.md) is generated from source version macros and the published catalogue. [Firmware files and checksums](../FIRMWARE.md) provides downloads. Use signed normal `.bin` for OTA and `-merged.bin` for full USB installation at `0x0`. Match target board and silicon revision.

## Historical References

[Technical reports and release notes](../REFERENCE-INDEX.md) remain available. They record their original state, sometimes only in their original language. Old trials, clocks and fault findings are not current approvals. All current handbook chapters are available in both German and English.

## Maintaining Documentation

Update both languages together. Regenerate version matrices after source/catalogue changes and validate:

```powershell
python -m pip install -r tools/requirements-docs.txt
python tools/check_documentation.py --write
python tools/check_documentation.py
python -m unittest discover -s tools/tests -p test_documentation.py
```

The checker validates language pairs, current local links/headings, source versions, release catalogue and selected capacity/partition bounds. It does not replace hardware tests.
