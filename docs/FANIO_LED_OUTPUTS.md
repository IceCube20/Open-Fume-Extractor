> **Diese Anleitung wurde abgelöst / This guide has moved.**
>
> Aktuell: [Deutsch](de/fan-io.md) | [English](en/fan-io.md).
> Der folgende Text bleibt als historische Referenz erhalten und kann ältere Vorgaben enthalten.
> The text below is retained as a historical reference and may contain superseded instructions.

---

<details>
<summary>Historischer Anleitungstext / Historical guide text</summary>

# Fan/IO LED Outputs

MCU 2.1.47 adds virtual LED outputs for Fan/IO 1.1.78 and Fan/IO Pro
1.1.73. Rebuild both the MCU and the affected module before using them.
Existing firmware without `led_schema=1` keeps its original editor and commands.

## Configuration

The existing GPIO hardware editor configures one addressable strip per module:

- Disabled by default; the data GPIO comes from the existing pin list.
- Reserved GPIOs and collisions with inputs, outputs, fan or pressure sensor
  pins are rejected by both the editor and the module.
- Up to 128 pixels and 32 independently named logical channels.
- WS2812/WS2812B GRB/RGB and SK6812 GRBW/RGBW at 800 kHz.
- Each channel controls a pixel range, color and effect.
- Effects run locally at up to 25 updates per second, outside the bus state lock.
- Higher channel numbers win when active pixel ranges overlap.
- Outputs turn off after MCU communication loss, during module OTA, on reboot
  and after a successful hardware configuration change.

Use an appropriate external LED power supply and signal interface. The GPIO
is a data output, not a power source. The pixel limit is a software limit,
not a power-supply rating. Physical strip operation still needs hardware testing.

Configured channels appear in both the Boolean Designer and additional rules.
They are indicators, not candidates for the extractor's main output.
The existing limit of 32 distinct Boolean output targets remains unchanged.

## First Indicator: Step by Step

1. Update the MCU and the Fan/IO module to the versions listed above or newer.
   Back up the existing GPIO assignments before changing hardware configuration.
2. Open the module's GPIO hardware editor. Enable the LED strip, choose a free
   data GPIO from its existing pin list and select the actual strip's color order
   and RGB/RGBW model. Do not reuse a reserved or already assigned pin.
3. For an eight-pixel strip, set the physical pixel count to 8. Start with low
   brightness and a suitable external supply; connect grounds as required by the
   hardware. Never power a strip through the data GPIO.
4. Enable channel 1, give it a short meaningful alias, choose **First LED = 1**
   and a range of 4 pixels, then choose its color and solid/blink/breathe effect.
   The editor numbers pixels from 1; the protocol stores zero-based offsets.
5. Commit the hardware configuration. The successful commit turns active LED
   outputs off; it does not automatically create a rule to turn them back on.
6. Add a routing rule or Boolean definition with that named LED channel as its
   output. For example, use an explicit system activity signal as the input.
   Save and enable the rule, then verify both the on and off states.
7. Add more channels for other non-overlapping ranges as needed. If active ranges
   overlap, the higher channel number takes priority, not the last edited one.

An enabled channel defines how its pixels look **when its logical output is on**.
It is not permanently on just because its configuration checkbox is enabled.
Changing the color/effect is a hardware configuration operation; routing controls
its Boolean on/off state. These indicators do not replace safety-rated signalling.

## Protocol / Storage

### Hardware Editor Backups

MCU 2.1.56 adds file export/import to the Fan/IO and Fan/IO Pro hardware editor.
On P4, the same actions are available through the existing USB destination/file
picker. USB actions do not appear on MCU-S3.

The JSON format is identified by product `Open Fume Extractor`,
kind `fanio-hardware` and module type `FAN_IO` or `FAN_IO_PRO`.
MCU 2.1.56/57 exported schema `1`; 2.1.58 exports schema `2` including per-channel
brightness and still accepts schema-1 imports.
MCU 2.1.91 exports schema `3` with the configurable minimum fan speed and still
accepts schemas 1 and 2. See [RPM monitoring](FANIO_RPM_MONITORING.md).
It includes all eight input and output slots, their GPIOs, aliases, active levels
and pulls, the fan configuration, Pro filter configuration and all 32 LED zones.
Filter calibration/runtime, active outputs, device identity, network credentials
and routing/logic definitions are not hardware-editor settings and are not copied.

Export uses the current editor draft. Import first validates types, sizes, GPIO
availability, collisions, channel ranges and the target firmware's LED effects.
It stages a new editor draft without sending commands. Review the settings and
explicitly choose **Save to module** to commit through the existing atomic
configuration transaction. The destination module's address and UID are retained.
Fan/IO and Fan/IO Pro files cannot be exchanged silently.

Hardware files are limited to 64 KiB. The USB picker applies this limit before
reading the file; it does not impose a new general USB file-size limit. Closing
or changing the editor during an asynchronous import invalidates that import.

### Color and Effects Update

MCU 2.1.55, Fan/IO 1.1.79 and Fan/IO Pro 1.1.74 add:

- Automatic RGB-to-RGBW conversion: the common RGB component drives the white
  emitter, with the remaining color on RGB. The color picker is sufficient;
  there is no extra white slider.
- Existing manual W values are retained in storage and included in the displayed
  color. Choosing a new color clears that legacy W override.
- Legacy W-only colors are also converted to RGB when changing to WS2812,
  so a white-only setting no longer becomes invisible on an RGB strip.
- Five more effects, keeping the original numeric IDs unchanged:

| ID | Effect |
|---|---|
| 0 | Solid |
| 1 | Blink |
| 2 | Breathe |
| 3 | Heartbeat |
| 4 | Chase |
| 5 | Scanner |
| 6 | Rainbow |
| 7 | Twinkle |

The module advertises `led_effect_max=7` and `led_auto_white=1`.
The MCU only offers the original three effects for older modules. Update both
MCU and module before selecting the new effects. RGBW automatic conversion is
performed in the module, not merely in the browser.

The strip now uses a dedicated SPI2/DMA waveform instead of NeoPixel's shared
RMT transport. The whole frame is encoded in internal DMA RAM before sending,
with model-specific high times and 400 us low reset guards before and after the
frame. There are no per-pixel interrupts to refill RMT memory. The data GPIO is
still chosen from the existing pin list; no SPI clock or chip-select wire is
needed. SPI2 must be available; allocation failures reject the configuration,
rather than silently falling back to a different signal timing.

Status LEDs keep their existing transport and do not switch the strip's output
pin between frames. At 128 RGBW pixels, the encoded DMA allocation is 5920 bytes.
Communication loss, OTA and configuration changes retain their off/failsafe
behavior. Transfers are completed before the buffer is reused; failed transfers
are retried instead of being remembered as successfully displayed.

These changes address software-side transmission hazards. They do not rule out
supply dips, unsuitable logic levels or wiring problems. Verify operation on
the real strip under bus/WiFi load. Espressif documents interrupt-latency risks
for non-DMA RMT transmission in its
[RMT programming guide](https://docs.espressif.com/projects/esp-idf/en/release-v5.3/esp32/api-reference/peripherals/rmt.html).

At this release hardware storage remained version 4. Old firmware may reject configurations
containing effects 3..7; switch all channels back to effects 0..2 before a
downgrade and retain a record of the GPIO configuration.

### Scanner Endpoints and Twelve Effects

Fan/IO 1.1.80RC and Fan/IO Pro 1.1.75RC fix the scanner's final pixel.
The old integer triangle reached that endpoint only at the exact turn instant.
At 25 FPS, a four-pixel / 1000 ms zone could therefore repeatedly visit only the
first three pixels. The corrected discrete reflection gives each endpoint a full
step. Existing zone offsets, lengths, colors and effect ID 5 remain unchanged.

MCU 2.1.57 adds the following selections for modules advertising
`led_effect_max=11`; IDs 0..7 are unchanged:

| ID | Effect | Behavior |
|---|---|---|
| 8 | Reverse chase | Moving head and trailing pixels in the opposite direction |
| 9 | Dual scanner | Two mirrored scanner heads |
| 10 | Color wipe | Fill the zone, then empty it |
| 11 | Brightness wave | Spatial brightness wave using the selected color |

The scanner fix only requires the module update. Selecting effects 8..11 requires
the new MCU and module firmware. Older modules keep their advertised effect limit.
Files exported with earlier versions remain readable. Storage remained version 4 for this update,
but before downgrading, select effects supported by the older module firmware;
unsupported effect IDs can make that firmware reject the hardware configuration.

The native regression test uses a ten-pixel RGBW strip with a red four-pixel scanner
and a separate blue zone starting at pixel five. It verifies all four scanner pixels
at 40 ms frame intervals for all 40 starting offsets, without changing the adjacent
zone. Head bounds/reachability are checked separately for lengths 1..128. Very short
periods on long zones can still skip positions at the 25 FPS rendering limit.

### Per-Channel Brightness

MCU 2.1.58, Fan/IO 1.1.81RC and Fan/IO Pro 1.1.76RC add a 0..100 percent
brightness slider per logical LED output/zone. It scales all pixels in that zone
and all twelve effects, including automatic RGBW white. Effective output is
effect level multiplied by strip brightness and channel brightness. Thus 25 percent
strip brightness with 50 percent channel brightness gives 12.5 percent before
8-bit output quantization. A channel cannot bypass the strip's brightness cap.
Zero brightness makes a zone dark but does not change its logical on/off state.

Modules advertise `led_channel_brightness=1` and separate
`led_ch_brightness0`..`led_ch_brightness31` descriptor fields. Existing `led_chN`
records and their aliases are unchanged. Older modules do not get a dimmer or an
unsupported brightness command. A dimmed profile cannot be silently imported into
an unsupported target.

Hardware storage version 5 adds 32 brightness bytes. Versions 1..4 are migrated
with 100 percent channel brightness, preserving GPIOs, aliases, fan/filter settings,
zones, colors and effects. Loading a V4 record does not rewrite it; the next explicit
hardware save writes V5. Older module firmware cannot load V5 hardware records.
Keep a hardware export before downgrading.

Hardware-file schema 2 requires the per-channel `brightness` field (integer
0..100). Schema 1 remains readable and omitted values default to 100. Export/import
from the computer and through the P4 USB picker preserve these values.

`CMD_IO_CONFIG` uses the existing begin/commit/abort transaction:

- Action 8: `action, pin, model, brightness, countLE16`.
- Action 9: `action, channel, enabled, firstLE16, countLE16, r, g, b, w,
  effect, periodLE16, name[0..18]`.
- Action 10: `action, channel, brightnessPercent`, three bytes. Applied in the same
  atomic transaction as the existing color/range settings, not as a live bus stream.
- Entity IDs 100..131 are Boolean channel states and controls.
- Bulk state reads use entity 99: eight bytes containing a little-endian
  state mask and enabled mask. The MCU expands these to the individual states,
  avoiding 32 separate bus queries. Non-Fan/IO modules keep their original IDs.

The current hardware configuration version 5 migrates versions 1..3 with LEDs
disabled and V4 with its existing LED zones preserved at 100 percent channel
brightness. GPIO assignments and aliases are preserved. Older module firmware
cannot read version 5; keep a configuration export before updating or downgrading.

## Web UI

The theme selector provides Auto, Light and Dark, stored per browser.
Wire selection supports Ctrl/Shift-click on desktop and the selection tool
with larger wire hit areas on touch screens. Selected wires can be deleted or
their manual routes unlocked together.

## Verification

- `python tools/tests/check_fanio_led_native.py`
- `node tools/tests/test_led_theme_browser.cjs`
- `node tools/tests/test_logic_selection_browser.cjs`
- Arduino CLI compile for both Fan/IO modules.

</details>
