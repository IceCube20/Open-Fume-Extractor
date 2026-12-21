# Modules and Attached Devices

[Handbook](README.md) | [Deutsch](../de/modules.md)

Applies to the [current firmware matrix](versions.md).
## Common Workflow
Install the exact firmware, discover the module, verify its unique address/serial number and alias, then configure the local device interface or hardware profile. Save and read settings back after restart. OTA uses the normal signed file for that exact target.
| Address family | Devices |
| --- | --- |
| `0x10..0x1F` | JBC FAE Bus and JBC USB |
| `0x20..0x2F` | Fan/IO and Fan/IO Pro |
| `0x30..0x3F` | Weller Zero Smog |
| `0x40..0x4F` | all display variants |
| `0x50..0x5F` | Universal RS232 |
| `0x60..0x6F` | Modbus RTU |
These are address families, not a promise that every range can be fully populated simultaneously. Total capacity is 16 modules on S3 and 32 on P4.
## JBC FAE Bus
Monitors a compatible station interface and supplies Work/Stand. After a successful handshake, Stand remains meaningful while Work is off. This local connection is not the OFE bus.
Check station identity, address and connection flags. The emulated FAE variant is configured for one extraction workplace. Device IDs are separate from firmware identity and are not universal constants shared by original devices. Do not copy unknown IDs from another installation.
Test tool removal/replacement, after-run, renewed Work during after-run and station disconnection.
## JBC USB
ESP32-S3 host for supported JBC stations with a CP210x interface; provide protected 5 V VBUS. Port count, station class, state, counters and settings depend on the detected station. Not every station supports every value or write command.
Unsupported controls disappear after station-class/descriptor reconciliation. Service queries provide targeted additional reads; do not invent unsupported or empty values. Peripheral indications come from the station and do not automatically establish an OFE output.
## Weller Zero Smog
Use the appropriate RS232 level interface. The local serial link runs at 1200 baud. Fan enable, power, RPM, light and filter data depend on the supported device.
Filter interval Off disables the programmed timer and resets its runtime counter. Use Reset filter operating time after filter replacement when retaining the interval. Reported filter condition and elapsed runtime are different data.
Last readings may remain during disconnection; they are not fresh measurements. Optional link warnings can be muted, but a disconnected required output still reports a device-link error.
## Fan/IO and Fan/IO Pro
Use the GPIO hardware editor for the main fan, native inputs/outputs, aliases and LED channels. Pro additionally supports pressure/filter functions. Edits are staged; only a confirmed configuration is applied on the module. See [Fan/IO](fan-io.md).
## Universal RS232
A profile defines UART framing, requests/replies, checksum, conversion and up to 32 entities. Never connect RS232 voltages directly to GPIO. Establish valid local replies with a known device before assigning extraction roles. See [profiles](profiles.md).
## Modbus RTU
A local Modbus master uses its own RS485 transceiver, separate from OFE. Take slave address, function, register, scaling and write permission from the device manual. Protocol addresses are zero-based; a manual's 40001 notation is not automatically the transmitted value.
An absent device produces local disconnection state, not repeated response timeouts solely because nothing is attached. Those timeouts are a separate diagnostic for an established responding link.
## Acceptance and Faults
Check OFE-online and attached-device connectivity separately. Test outputs in a safe setup first: polarity, start/stop, feedback, RPM, filter state, communication loss/recovery and persistence. Warnings are yellow and errors red; disabling optional monitoring does not erase real hardware or required-output faults.
Continue with [hardware](hardware.md), [bus](bus.md), [diagnostics](diagnostics.md) and [updates](updates.md).
