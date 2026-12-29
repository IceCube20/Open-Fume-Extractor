# Displays and the Complete Alarm List

[Handbook](README.md) | [Deutsch](../de/displays.md)

Applies to the [current firmware matrix](versions.md).
## Four Separate Targets
| Display | Interface / distinction |
| --- | --- |
| JC3248W535C_I_Y 320x480 | AXS15231B QSPI |
| ST7796 320x480 | SPI, FT63x6 touch |
| Guition JC8048W550 800x480 | S3 RGB, dedicated high-performance SDK |
| ELECROW CrowPanel Advanced 5-inch 800x480 | P4 PRE-V3, RGB/ST7262 and GT911 |
Do not interchange images. The P4 display is neither a Waveshare MCU nor a generic P4 board. See the [version matrix](versions.md).
## RS485, WiFi and Bluetooth
Automatic mode prefers available RS485 and can fail over to saved authenticated WiFi pairing. The icon shows the active transport. WiFi arcs indicate reception; unused arcs remain gray.
Wired setup: open MCU display pairing for the correct serial number, select System > Connection on the display, import network settings and enter its pairing code. Test wireless operation separately afterward.
Wireless setup: start Bluetooth pairing on the display, search on the MCU, select its serial number and confirm the six-digit comparison code on both sides. Bluetooth is for provisioning, not continuous status traffic.
SSID, password, MCU address and pairing code can be entered manually. Delete pairing only intentionally, not as routine alarm acknowledgement.
## Home, Modules and Alarms
The JBC summary comes first, followed by the selected main-output card and then the remaining supported modules. Colors distinguish warnings, errors and updates. OFE-online and local-device connectivity are separate.
With MCU 2.2.1RC and current display firmware, all four variants show every active MCU alarm individually in a vertically scrollable list. Eight reusable rows represent the full list; it is no longer limited to six details.
The screensaver uses the same total. `+N more` includes all remaining alarms, including while detail pages are loading. Critical alarms beyond item six still produce a red indication. Removed alarms reduce both the count and scroll range.
Update both MCU and display. An old MCU still supplies only six details; a newer display cannot manufacture missing data.
## Orientation and Backlight
Select 0° or 180° in display System, the MCU module card or supported MQTT/HA entities. Orientation is saved and changes with a brief blanking interval, without a normal reboot.
Normal brightness and screensaver dimming are separate. Automatic backlight-off modes are Off, Only in power saving and Always, with a 1-60 minute delay. With lighting off, the first touch only wakes it; release and touch again to avoid activating a hidden control.
## Updates and Location
Self-updates display the actual WiFi/RS485 transport and close connection setup if needed. Other module updates are shown too. Abort/completion states leave the exclusive update screen.
Locate from the MCU shows a flashing dialog on supported firmware and keeps the backlight awake. It does not change pairing.
## Rendering and Diagnostics
Starting with QSPI 1.4.63RC, ST7796 1.0.73RC, S3 RGB 1.4.93RC and P4 RGB 1.0.54RC, fan rotation is sampled every 16 rather than 33 ms. The icon, rotation speed and render profiles are unchanged. This tunes the shared LVGL animation timer; actual visible frame rate still depends on rendering and transport costs.

With MCU 2.2.5RC, select a display in the web **CLI** tab to use the same command parser as its local serial connection. `help` lists the commands actually available on that display, for example `perf`, `render`, `tile`, `ppa`, `refresh`, `timerdiag` or `qspi`. Not every display type supports every command. Commands use the active OFE transport, including paired WiFi.

Commands execute outside the bus task. Replies up to just under 8 KiB are paged; updates block execution. Render/tile commands that restart return their reply first. Restart follows complete retrieval, or the ten-second reply timeout if retrieval is abandoned. Browser cancellation does not undo changes already executed. Long hardware tests can temporarily pause the display, just like local CLI tests. Automatic PERF lines remain local serial logs, not a web live stream.

Retain released profiles: S3 RGB uses the 80-MHz PSRAM/flash SDK, 16-MHz PCLK and synchronized rotated rendering; P4 RGB uses 24-MHz PCLK, its fast 0° path and the FULL rotation path at 180°. Do not enable automatic boot-resync as a supposed repair.
Measured OFE benchmarks are not FPS guarantees: about 18-20 FPS on S3 RGB, about 50 FPS at P4 0° and 28-30 FPS at 180°. A stationary UI can correctly report 0 FPS.
`perf` prints once; `perf auto on|off|status` controls automatic output, off by default and RAM-only until reboot. RGB targets provide `busdiag` and `busdiag reset` for controlled measurements. `rgbresync` and render/clock experiments are diagnostic tools, not normal operation or tuning recommendations.
S3 RGB 1.4.97RC can reduce SRAM tile height within the existing safety reserves instead of abandoning hybrid mode merely because the requested size is unavailable. `render` reports requested and actual lines separately; requesting 40 and using 36 is valid. Real memory exhaustion still triggers safe fallback. [Details](../S3-Hybrid-Tile-1.4.97RC.md).

Continue with [building](building.md), [diagnostics](diagnostics.md) and [updates](updates.md).
