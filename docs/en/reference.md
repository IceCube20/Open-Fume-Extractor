# Developer and Source Reference

[Handbook](README.md) | [Deutsch](../de/reference.md)

Applies to the [current firmware matrix](versions.md).
## Ownership
| Source path | Responsibility |
| --- | --- |
| `OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src` | shared MCU application, web, scheduler, MQTT, logic |
| `OpenFumeExtractorMCU_P4` and `OpenFumeExtractorMCU_P4_POE` | prepared board-specific MCU sketches |
| `Module/<module>` | local device protocol, GPIOs, persistent module configuration |
| `tools/boards` | board/SDK preparation and image/partition checks |
| `tools/tests` | source, native, browser and SDK checks |
| `flasher` and `firmware` | published catalogue, manifests and images |
| `updates` | board-specific C6 approvals |
These are historical technical identifiers. Product labels are MCU-S3/MCU-P4; blindly renaming protocol targets or update URLs can break compatibility.
## Serial CLI
Use 115200 baud and newline-terminated commands. Read `help` on the actual firmware for its supported command set.
| MCU command | Purpose |
| --- | --- |
| `status`, `modules`, `module 0x50` | status and module details |
| `routes`, `bus`, `network`, `mqtt` | focused diagnostics |
| `scan` | explicit discovery |
| `monitor on` / `monitor off` | control monitoring output |
| `webauth reset` | restore compiled web credentials |
| `network reset` | clear networking and restart setup |
| `restart` | restart |
Display commands include `perf`, `perf auto on|off|status` and RGB `busdiag`/`busdiag reset`. Render/clock/resync commands are experiments, not blanket FPS recommendations.
## APIs and Models
Web and integrations use authenticated local endpoints such as `/state`, `/logic/list`, `/update/c6/status` and `/usb`. A URL is not a promise of an arbitrary public write API. Take schema, authentication and CSRF requirements from the current handler.
Cross-task status snapshots belong to their producer; modify LVGL objects only in GUI context. Validate complete packet/profile lengths before publishing state. Do not block OTA/storage work while holding shared bus/status locks.
A new capability needs matching descriptor, MCU, display, MQTT and native-HA handling. Do not substitute plausible zeroes for unknown measurements.
## Documentation and Tests
`docs/de` and `docs/en` are current handbooks. Language switching and topic coverage must stay paired. The generated [version matrix](versions.md) and source-fact checks detect silently stale numbers.
Historical experiment/fault reports are in the [reference index](../REFERENCE-INDEX.md). Their old versions and test results are not retroactively converted to current approvals.
Choose relevant `tools/tests` for functional changes. Alarm pages use `python tools/tests/check_display_alarm_pages.py`; documentation checks are described in the handbook.
## Publishing
Publish approved community images only. Check version, source hashes, architecture, P4 revision bounds, merged app and actual partition tables first. Signed OTA packages and complete images are distinct files.
Existing GitHub Actions publish firmware assets on catalogue/firmware changes and the web flasher through Pages. Documentation-only changes need neither new firmware versions nor re-signed binaries.
Do not publish private configuration, keys, SDK archives or unredacted device captures. Review existing user changes before public bug reports or regeneration.
