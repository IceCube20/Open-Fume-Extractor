# Reset, Crash and Fault Diagnostics

[Handbook](README.md) | [Deutsch](../de/node-crash-diagnostics.md)

## Operation

In the MCU web **CLI** tab, select the MCU itself or the desired module/display.
The new queries are also available on local serial CLI:

| Command | Result |
| --- | --- |
| `resetinfo` | Last reset reason, current firmware, UID, uptime and RTC boot counter |
| `faults` | Decoded current fault and connection states |
| `crash` | Core-dump storage state, size and available crash summary |
| `crash download` | Download the stored binary core dump in the MCU browser |

The **Crash report** button starts the same download. **CLI log** downloads the visible console text instead. Older module firmware disables the crash-report button while retaining existing CLI queries.

For offline Windows analysis, use the [OFE Crash Viewer](../../tools/crash-report-viewer/README.en.md): double-click `Start-OFE-Crash-Viewer.cmd`, select the dump and its matching firmware ELF, and export a readable text or JSON report. Mismatched ELFs are rejected before symbolization.

Update the relevant MCU and modules/displays using the current release packages or your own builds. Corresponding versions:

| Target | Version |
| --- | --- |
| MCU-S3 / MCU-P4 / MCU-P4 PoE | 2.2.6RC, with Developer suffix where configured |
| Fan/IO / Fan/IO Pro | 1.1.90RC / 1.1.85RC |
| JBC FAE / JBC USB | 1.1.79RC / 1.1.95RC |
| Weller / Universal RS232 / Modbus RTU | 1.1.93RC / 1.0.89beta / 1.0.76beta |
| QSPI / ST7796 display | 1.4.64RC / 1.0.74RC |
| S3 RGB / P4 RGB display | 1.4.94RC / 1.0.55RC |

## What Is Preserved

The ESP panic handler can save a core dump to its existing flash partition when a crash occurs. This is **not a recording of the complete UART log**. Normal-operation logs, ROM boot messages and earlier crashes that were not saved cannot be reconstructed afterward.

At startup the firmware checks dump size and integrity once. It caches the task name, program address, available panic reason and, on Xtensa, available backtrace. RISC-V stack analysis is performed on the computer. Depending on the SDK, the displayed ELF SHA-256 may only be a prefix.

A stored report can belong to older firmware. Keep the **ELF file from the exact crashed build** for reliable function/source-line decoding; do not substitute the next rebuilt ELF.

Our CLI does not erase dumps or relocate/enlarge partitions. A new crash can overwrite the previous report. Checked existing module exports reserve core-dump storage; the actually installed partition table and SDK configuration remain authoritative. Missing partition, disabled SDK support, empty storage and invalid dumps are reported explicitly.

Power loss, some watchdog/hardware resets and failures while saving do not necessarily produce a valid dump. The RTC boot counter is **not a persistent lifetime counter**; retention depends on the reset and power supply.

## Transfer and Limits

The MCU reads its own report directly. Module/display downloads use the existing authenticated CLI web API and OFE transport, including paired WiFi displays. Each query reads at most 256 dump bytes. Bounded CLI pages leave normal bus work running between blocks.

A boot-session token, offset/size checks and per-block/full CRC32 checks prevent incomplete, corrupted or mixed-after-restart data from being saved as a valid file. This is an integrity check, not additional cryptographic authentication. Browser downloads are capped at 1 MiB.

Updates block the relevant reads. Cancelling in the browser creates no partial download and leaves device storage untouched. `crash read <token> <offset>` is the internal bounded Base64 read command; `crash download` on local serial CLI does not launch a browser download.

**Core dumps can contain credentials and other memory contents.** Store locally and review before sharing. The downloaded `.bin` is the raw ESP core-dump file including its header. Analyze it with the matching ELF and [Espressif tools](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32/api-guides/core_dump.html). It is not flashable firmware.

## Interpret Faults

Modules expose actual raw bits; optionally muted connection warnings can still appear in diagnostics. `faults` neither changes nor acknowledges faults.

JBC FAE labels its MCU-provided FAE error mask separately. JBC USB reports connectivity and the pending-error flag without inventing an unknown station error. Universal/Modbus distinguish local connectivity, response timeouts, checksum errors and Modbus exceptions.

Displays report their local MCU connection and MCU alarms already received, identifying missing detail pages or potentially stale data after disconnection. The MCU distinguishes its alarm policy from raw module bits. This is a snapshot, not an event history.
