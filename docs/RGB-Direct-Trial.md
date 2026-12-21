> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# S3 RGB DIRECT Trial

Experimental firmware for the **JC8048W550 ESP32-S3 RGB 800x480 display only**.
Not for the QSPI, ST7796 or P4 display. Production sources/build flags are not
modified. No hardware is flashed by the generator or build check.

## Configuration

- Two panel-owned RGB565 PSRAM framebuffers: 768,000 bytes each.
- LVGL DIRECT mode, initially drawing into hidden framebuffer 1.
- Original GPIOs, porches, polarities, 16 MHz pixel clock and 10-line bounce
  buffers retained. GUI remains core 1 / priority 2; transport remains unchanged.
- Rotation 0 instead of the production software rotation 180. The test image is
  therefore upside down relative to the normal installed orientation. Turn the
  enclosure for this test; touch follows the same unrotated coordinate mapping.
- No separate 40-line internal-SRAM LVGL drawing tile.
- Existing WiFi/RS485, module cards, telemetry, snapshots, locating and OTA stay
  present. Firmware is labelled `1.4.68RC-DirectTrial` for the current 1.4.67 base.

The design follows the DIRECT/two-framebuffer experiment documented by
[TigerTouch](https://github.com/TigerTag-Project/Tiger-Touch/blob/main/docs/HARDWARE.md#drawing-speed),
without importing its board pinout, 23 MHz clock, 120 MHz memory settings or
task priorities. It uses our installed IDF 5.4 callback API.

## Swap Safety

The RGB interrupt is allocated during panel initialization on core 1. Presentation
must stay on that same core. The completion semaphore is armed **after** the
driver receives the framebuffer pointer. Earlier boundaries are ignored; a
boundary during submission can cost another refresh, but cannot prematurely
release the previously displayed framebuffer. This relies on the single-core
task/ISR ordering and is not a general cross-core swap API.

Wait for `on_frame_buf_complete`, not VSYNC or color-copy completion. With bounce
buffers this is when the driver has consumed the framebuffer and selected the
next one. No explicit framebuffer cache flush is added. Only the last LVGL dirty
area presents a complete frame. On SDK error or a 250 ms completion timeout,
the trial logs `DIRECT TRIAL STOP` and restarts **without** giving LVGL an unsafe
flush-ready. There is deliberately no silent partial-mode fallback.

## Build

From the project directory:

```text
python tools/benchmarks/prepare_rgb_direct_trial.py
python -m unittest discover -s tools/tests -p test_rgb_direct_trial_source.py
python tools/tests/check_rgb_direct_trial.py
python tools/tests/check_rgb_direct_trial.py --build
```

The last command uses the existing OFE high-performance Arduino installation,
two compiler jobs and a separate build directory. It does not install an SDK,
change the normal board settings or upload to a serial port.

- Sketch: `tools/benchmarks/DisplayRgbDirectTrial/DisplayRgbDirectTrial.ino`
- App image after successful build:
  `firmware-tests/DisplayRgbDirectTrial/DisplayRgbDirectTrial.ino.bin`
- Build log: `tools/tests/build-checks/rgb-direct-trial/build.log`

Alternatively open the generated sketch in Arduino IDE and select the existing
**OFE Display 800x480 (High Performance)** board as for the normal RGB sketch.
Keep its original flash/PSRAM/partition configuration. Use the application image
for module OTA, not the merged flash image. Do not erase NVS. A tested USB route
back to the normal firmware should be available before trying the image.

## Hardware Comparison

1. Save a normal-build boot/performance log. Use the same theme, WiFi/RS485
   transport, MCU, module count and display page for both builds.
2. Flash only the intended S3 RGB display. Confirm `RC-DirectTrial`, `rotation=0`,
   `PCLK 16000000`, two PSRAM framebuffers and `LVGL DIRECT TRIAL` in its boot log.
3. Check all four touch corners, colors, text and the full visible panel area.
4. Scroll the module list and a long settings/detail page repeatedly. Capture
   multiple `LVGL PERF` and `RGB DIRECT` lines during movement, not only idle.
   `wait-max` and flush/handler wall times include waiting for the panel.
5. Watch for tearing, flashes, shifted frames and `timeouts` (expected zero).
   Then verify live module values, warnings and locating, over both transports.
6. Only after the picture is stable, test an OTA update/abort and return to the
   normal firmware. Stop if swaps time out or the display repeatedly reboots;
   restore the normal build through USB if OTA is not available.

A successful build/native test is not a hardware performance or stability result.
This trial stays separate until the user compares it on the actual panel.

## First Hardware Feedback

The user reported approximately **13 FPS instead of 20 FPS**, and the unrotated
image is unsuitable for the installed enclosure. DIRECT is therefore **not**
promoted into production. The next comparison uses the original, faster PARTIAL
path with its fused 180-degree copy, plus a separate memory-clock SDK experiment:
[RGB 120 MHz Trial](RGB-120MHz-Trial.md). The SDK's `mirror` API only transforms
CPU-copied rectangles; it does not rotate a directly submitted framebuffer.
