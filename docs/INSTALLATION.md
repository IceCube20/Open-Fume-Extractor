> **Diese Anleitung wurde abgelöst / This guide has moved.**
>
> Aktuell: [Deutsch](de/installation.md) | [English](en/installation.md).
> Der folgende Text bleibt als historische Referenz erhalten und kann ältere Vorgaben enthalten.
> The text below is retained as a historical reference and may contain superseded instructions.

---

<details>
<summary>Historischer Anleitungstext / Historical guide text</summary>

# Installation

## Required hardware

- one supported MCU: ESP32-S3 (16 MB flash / 8 MB OPI PSRAM), Waveshare
  MCU-P4 PRE-V3 (16 MB release profile / 32 MB PSRAM), or Waveshare
  MCU-P4 WIFI6-PoE-ETH V3.1+ (32 MB flash / 32 MB PSRAM)
- at least one compatible OFE module
- automatic-direction TTL-to-RS485 transceiver for each OFE node
- stable 5 V supply with adequate current reserve
- a USB flashing tool capable of writing a merged ESP32 image at address `0x0`

See [PINOUT.md](PINOUT.md) for GPIO assignments.

For the complete configuration workflow, continue with the
[MCU Guide](MASTER.md) and [Module Guide](MODULES.md).

## Firmware file types

Each target has two files:

| File | Purpose |
|---|---|
| `*-merged.bin` | complete first flash: bootloader, partition table and application |
| normal `*.bin` | cryptographically signed OTA package for the MCU update page |

Do not use the OTA file as a complete address-`0x0` image. Do not upload a merged
file through the web updater.

## First flash

The recommended method is the [GitHub Pages web flasher](https://icecube20.github.io/Open-Fume-Extractor/). Open it in a
current desktop version of Chrome or Edge, select the exact target and connect
the device over USB. See [GITHUB-PAGES.md](GITHUB-PAGES.md) when publishing a
new repository.

1. Disconnect the target from the OFE bus and attached equipment.
2. Select the exact merged image for the target.
3. Erase the complete flash when changing firmware family or partition layout.
4. Write the merged image to flash address `0x0`.
5. Reset the board and monitor its serial output at 115200 baud.
6. Reconnect the OFE bus only after the firmware starts correctly.

Expected flash sizes:

- MCU-S3, MCU-P4 PRE-V3, JBC USB and all four displays: **16 MB** release profiles
- MCU-P4 WIFI6-PoE-ETH V3.1+: **32 MB** release profile
- JBC FAE Bus, Fan/IO, Fan/IO Pro, Weller, Universal RS232 and Modbus RTU:
  **4 MB** ESP32 targets

Writing a 16 MB merged image to a 4 MB ESP32, or the reverse, is the wrong target
selection and must be avoided.

P4 PRE-V3 and PoE V3 must also match their image silicon-revision range;
a large enough flash chip alone is not sufficient. Do not force a mismatched
image. Back up an existing installation before changing partition layouts.

After commissioning, continue with the [current web guide](WEB-INTERFACE.md),
[module configuration](MODULES.md) and, on P4, [USB storage](USB.md).

## OFE RS485 bus

The OFE bus uses **250000 baud, 8N1**. Connect A to A, B to B and GND to GND.
Build a linear bus and avoid long stubs. Fit **120 ohm termination at the two
physical ends only**.

Address families:

| Range | Module family |
|---|---|
| `0x10`-`0x1F` | JBC FAE Bus and JBC USB |
| `0x20`-`0x2F` | Fan/IO and Fan/IO Pro |
| `0x30`-`0x3F` | Weller Zero Smog |
| `0x40`-`0x4F` | Displays |
| `0x50`-`0x5F` | Universal RS232 |
| `0x60`-`0x6F` | Modbus RTU |

## MCU commissioning

### Default setup credentials

After a first flash or network reset, the MCU starts its setup access point:

| Setting | Default |
|---|---|
| WiFi access point | `OpenFumeExtractor-XXXXXXXX` (the suffix identifies the MCU) |
| WiFi password | `extractor123` |
| Web username | `admin` |
| Web password | `extractor123` |

Change the web password under **Network Setup** during initial commissioning.
If the web credentials are lost, connect the serial console at 115200 baud and
enter `webauth reset` to restore the compiled defaults.

1. Open the IP address printed by the serial console or use the MCU setup
   access point when no WiFi credentials are stored.
2. Configure WiFi, web login and optionally MQTT under **Network Setup**.
3. Open **Bus Diagnostics**, scan for modules and run address assignment if needed.
4. Select the main extraction input and output on the status page.
5. Configure extraction level, work/stand after-run and optional after-run power.
6. Download a backup after the basic setup has been verified.

Useful serial CLI commands:

```text
help
status
modules
module 0x50
routes
bus
network
mqtt
scan
```

## Acceptance test

- every installed module appears online with the expected address and firmware
- no consecutive live misses are increasing
- main input starts the selected output
- after-run duration and after-run power work as configured
- web UI and display show the same alarms and values
- Home Assistant entities become available when MQTT is enabled
- settings survive an MCU restart
- backup export and restore have been tested

</details>
