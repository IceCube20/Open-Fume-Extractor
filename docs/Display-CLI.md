> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Display CLI: automatic performance output

From QSPI 320x480 1.4.52RC, ST7796 320x480 1.0.62RC, RGB S3 800x480
1.4.81RC and RGB P4 800x480 1.0.38RC, periodic performance logging is off
by default on every boot.

Use the serial monitor (newline-terminated commands):

| Command | Effect |
| --- | --- |
| `perf` | Print performance information once, as before. |
| `perf auto` or `perf auto status` | Show whether automatic output is enabled. |
| `perf auto on` | Enable the existing periodic LVGL PERF / SMALL PERF lines. |
| `perf auto off` | Disable those periodic lines. |

The switch is atomic across the CLI and GUI tasks, RAM-only, and never writes
flash. Rebooting always restores off. Invalid arguments leave the setting
unchanged. A line already being printed may finish after switching off.

Only automatic performance printing is gated. Measurement windows, counter
resets, telemetry, the on-screen performance view, manual `perf` queries,
explicit benchmarks and warning/error/update diagnostics remain unchanged.
`busdiag` / `busdiag reset` on the RGB displays also remain available.

## WLAN reception in the header

From QSPI 1.4.54RC, ST7796 1.0.64RC, S3 RGB 1.4.83RC and P4 RGB 1.0.40RC,
the WLAN glyph shows three reception levels. Initial thresholds are
-75 and -60 dBm; three dB hysteresis avoids flicker near a boundary. The GUI
samples the worker's synchronized RSSI fields once per second, without a new
scan or SDK call. Only a changed level redraws the icon. Link-state colors and
the wired serial-port symbol are retained; a missing association shows no arcs.

QSPI 1.4.55RC, ST7796 1.0.65RC, S3 RGB 1.4.84RC and P4 RGB 1.0.41RC restore the
exact original LVGL/Font Awesome WLAN symbol and its 4-bit antialiasing. Strong
reception uses the original `LV_SYMBOL_WIFI`; lower levels only remove complete
outer components of that same bitmap. The original size, spacing and vertical
alignment are retained. The three levels are point only, point plus inner arc,
and the complete original symbol (point plus both arcs).

## P4 raster alignment test

P4 1.0.40RC adds `rgbresync`. Use it once while the whole image is horizontally
shifted or wraps at the screen edges, then check whether the picture aligns.
This is a diagnostic/recovery test, not a confirmed fix for every panel offset.

The CLI only queues the request. The GUI defers it during updates, benchmarks
or a pending orientation change, blanks the backlight, drains outstanding
framebuffer handoffs, redraws the screen and requests the SDK's DMA restart at
VSYNC. It then restores the backlight. No reboot, NVS write, coordinate offset,
touch remapping, panel timing or periodic restart is introduced.

Record whether the command corrects the shift, whether the shift returns, and
whether it is present immediately after a cold start. A remaining fixed offset
needs separate panel timing/driver investigation; do not compensate it by moving
the UI and cutting off columns.

Owner's P4 comparison: resync did not remove the shift; PARTIAL mode 0 is aligned,
whereas native DOUBLE_DIRECT mode 2 and native FULL mode 3 remain shifted. This
narrows investigation to differences in the native render/scanout path, without
proving that live rotation introduced the fault. PPA-off comparisons are only
conclusive when `ppa` reports a working selector and an accepted off policy; the
reported startup log had `selector=unavailable`. Keep mode 0 as the currently
confirmed aligned fallback. No timing or pixel-offset workaround is applied.

The owner subsequently reproduced the shift by issuing `rgbresync` in aligned
mode 0. P4 1.0.42RC therefore omits only the forced native boot-resync for an
[isolated comparison](Display-P4-Boot-Resync-Test.md). Native rendering and normal
frame completion synchronization remain enabled. Do not issue `rgbresync`
during that comparison; it retains the old explicit restart path.

## P4 180-degree copy comparison

P4 1.0.43RC adds `rotcopy [fast|reference|status]` for native 180-degree FULL
frames. `fast` uses a fixed 1 KiB internal SRAM block workspace; `reference`
uses the original scalar in-place routine. After the candidate measured slower,
1.0.44RC restores reference as the default. The choice is RAM-only, with no
angle/profile/timer changes. See the [A/B test procedure](Display-P4-Rotation-Copy-Test.md).
The benchmark now labels its captured angle and copy backend. No speedup is
claimed until measured on the board; 0-degree and PARTIAL paths are unchanged.
