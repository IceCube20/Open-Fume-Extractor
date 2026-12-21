> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# S3 RGB 120 MHz Trial

## Status: Withdrawn First Image

The 1.4.69RC-Psram120Trial image does not boot on the tested JC8048W550.
Its 16 MiB quad flash reports JEDEC `0x852018`. The matching ELF decodes
`0x40380c9c` to `psram_adjust_timing_point_via_temperature` at
`esp_hw_support/mspi_timing_by_mspi_delay.c:882` in the pinned SDK.

That SDK's temperature-adjustment initializer accepts flash vendors `0xC8`
and `0x20` only. Vendor `0x85` returns `ESP_ERR_NOT_SUPPORTED` (`0x106`),
aborting startup before Arduino/LVGL. This is a vendor restriction on the
temperature adjustment, not proof of electrical failure at 120 MHz.

The normal 1.4.67RC application and 80 MHz bootloader were restored over USB;
all writes were hash-verified and NVS was not touched. The post-recovery serial
port was busy, so a successful application start still needs confirmation.
The first trial's manifest is marked withdrawn and its uploader rejects it.
Do not bypass the vendor check or remove temperature adjustment as an automatic
fix. A further experiment needs a reviewed configuration and hardware limits.

Experimental firmware for the **Guition JC8048W550 ESP32-S3 RGB 800x480 only**.
Not the QSPI, ST7796 or P4 display. Normal sources, installed SDKs, board menus
and NVS settings remain unchanged. No tool in the build sequence flashes hardware.

## Why This Variant

The first DIRECT trial was reported as about 13 FPS versus 20 FPS previously.
This candidate restores the normal PARTIAL renderer, 40-line internal-SRAM draw
buffer and fused 180-degree rotation. Touch uses the matching 180-degree mapping.
It does not rotate full DIRECT buffers in place or add a third framebuffer.

Only the separate memory SDK experiment changes:

- Octal PSRAM: 80 to **120 MHz**.
- Quad flash: 80 to **120 MHz** after boot, required for the matching F4R8 group.
- Experimental features and temperature-based PSRAM timing adjustment enabled.
- Original CPU 240 MHz, 64-byte cache lines, PSRAM XIP, WiFi settings and task
  priorities retained. Panel clock remains **16 MHz**, with original wiring,
  porches/polarities and 10-line bounce buffers.

Arduino 3.2.0 / IDF `2f7dcd862a` and managed-component versions stay pinned.
The IDF deliberately stores `80m` in the ROM-compatible image header even when
`CONFIG_ESPTOOLPY_FLASHFREQ_120M` is selected; do not patch that header to force
120 MHz. The matching SDK and bootloader perform high-frequency initialization.
Both memory clocks are part of the test; any gain cannot be attributed solely
to PSRAM. No performance gain or long-term stability is claimed before measuring.

## Build

These commands document the first experiment, not a currently approved build.
Rebuilding it does not resolve the vendor restriction described above.

The existing isolated source workspace is required at
`C:/esp/ofe-s3-3.2.0-wifi-sram`. New build/export files stay in its `rgb-120-v1`
subdirectory, not the OFE project or an installed Arduino package.

From the project directory:

```text
python tools/benchmarks/prepare_rgb_120_trial.py
python -m unittest discover -s tools/tests -p test_rgb_120_trial.py
python tools/boards/s3_rgb_120_sdk.py configure
python tools/boards/s3_rgb_120_sdk.py build --jobs 4
python tools/boards/s3_rgb_120_sdk.py export
python tools/boards/s3_rgb_120_sdk.py firmware
```

The generator is labelled `1.4.69RC-Psram120Trial` for the current 1.4.67 base.
Compilation fails with a normal 80 MHz SDK. Changing only a sketch flag or
`sdkconfig.h` is not a real PSRAM frequency change. The SDK audit rejects
unrelated configuration changes and records replaced source-built archives.

## First Installation

Use **USB**, not application-only module OTA, for the first 120 MHz test so that
the matching bootloader is installed. Close the display's serial monitor first.
Replace `COMxx` below with the **S3 RGB display's port, not the MCU's port**:

```text
python tools/benchmarks/flash_rgb_120_trial.py --port COMxx --dry-run
python tools/benchmarks/flash_rgb_120_trial.py --port COMxx
```

This explicit helper checks the exported hashes and flash ranges, then writes
only bootloader, partition table, OTA boot selection and application. It does
not erase the chip or write the NVS range at 0x9000. Do not write the padded
`merged.bin` across the whole chip: its gaps would overwrite saved settings.

Keep the known-good normal firmware and a working USB recovery route ready.
To roll back, upload the normal RGB sketch with the original **OFE Display
800x480 (High Performance)** board; that also restores the normal 80 MHz
bootloader. Do not rely on OTA if high-frequency memory access is unstable.

## Hardware Comparison

Confirm `RC-Psram120Trial`, PSRAM 120 MHz, the normal 180-degree image/touch and
PCLK 16000000 in the boot log. Check colors and all four touch corners. Repeat
the same scroll test/page/theme/module count and send several `LVGL PERF`
lines during movement. Also check live data, WiFi/BLE, reconnect and OTA.

Run cold boots and a longer warm operation. Stop and restore the normal build
on corruption, flashes, unexpected resets or transport regressions. Temperature
tuning mitigates a documented risk; it does not certify the particular board
or flash chip for 120 MHz.

References: [Espressif memory clock combinations and temperature risks](https://docs.espressif.com/projects/esp-idf/en/v5.4.3/esp32s3/api-guides/flash_psram_config.html),
[pinned RGB driver](https://github.com/espressif/esp-idf/blob/2f7dcd862a62ec7380abe3e64c952d8038661463/components/esp_lcd/rgb/esp_lcd_panel_rgb.c).
