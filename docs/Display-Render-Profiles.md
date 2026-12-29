> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# RGB display render profiles

Prepared follow-up: [S3 adaptive SRAM tile selection in 1.4.97RC](S3-Hybrid-Tile-1.4.97RC.md).
A requested B40 can use a smaller safe tile in HYBRID without reverting render 8.
The historical promotion settings below are not a current firmware version table.

The tested Render CLI implementations have been promoted into the normal sketch
folders. Production defaults changed; new binaries must be compiled and tested.
No installed SDK or watchdog configuration is changed by this promotion.

| Sketch | Version | Default | Orientation | Buffers |
| --- | --- | --- | --- | --- |
| `Module/DisplayModule_800x480` | 1.4.78RC | render 8, tile 40 | 180 degrees | 3 PSRAM framebuffers + internal 40-line tile |
| `Module/DisplayModule_P4_800x480` | 1.0.35RC | render 4 | 0 degrees | 3 PSRAM framebuffers, no separate internal tile |

The S3 deliberately uses the already tested TRIPLE_PARTIAL hybrid mode, not a
modified DIRECT renderer. In-place rotation of a DIRECT framebuffer is unsafe
with LVGL's normal damage synchronization. Mode 4 remains available at its
original 0-degree orientation; it is not silently relabeled as the hybrid mode.
The P4 retains the tested image-enabled PPA policy, 65537-pixel hardware-fill
threshold, 16 ms refresh period, 24 MHz pixel clock and 20-line bounce buffers.
The S3 stays at 80 MHz PSRAM, 16 MHz pixel clock and 10-line bounce buffers.
Both use the contiguous 512 KiB PSRAM LVGL widget pool.

## First boot and saved settings

Production uses NVS namespace `display`, keys `render_profile` and (S3)
`render_tile`. Old experimental keys `render_mode` and `tile_lines` are left
untouched but not imported. This ensures an S3 previously tested in mode 4
starts in the correct 180-degree production mode after this update.

The default is used only when the production key is absent. Subsequent explicit
CLI selections are preserved. `render reset` deliberately selects reference
mode 0, not the production default. On S3, `tile reset` selects automatic tile
sizing. To restore the production choices explicitly:

```text
S3: render 8
S3: tile 40
P4: render 4
```

Each setting command restarts the display. P4 `ppa reset` and `refresh 16`
select the standard RAM-only fine-tuning settings, which also reset on boot.

The existing unconfirmed-boot marker, one-pending-frame rule, epoch-based
completion and timeout failure handling remain in place. A failed S3 hybrid
boot falls back to mode 0; a failed P4 triple boot falls back to mode 2, then
mode 0 if necessary. Explicit fallback modes are not overridden by defaults.

## Maintenance and verification

The P4 sketch is now maintained independently because its native render and PPA
paths differ from the S3 hybrid path. The historical S3-to-P4 generator refuses
to overwrite it, including with `--force`. Its `--check` option instead verifies
the reviewed P4 file hashes and shared transport files against the S3 tree.
Review changes before refreshing the manifest; do not treat a refreshed hash
as a substitute for testing.

`tools/boards/promote_render_profiles.py` emits reviewable patches from the
owner's supplied source folders. It never writes firmware, compiles or flashes.
Build exports and trial READMEs are not copied into the normal sketch folders.
Detailed diagnostics remain CLI/benchmark controlled; full render diagnostics
remain disabled in `build_opt.h`.

Compile both normal sketches with their existing custom board profiles, then
check startup profile, touch alignment, scrolling, module details, OTA and
bus/WiFi operation. Reported donor benchmarks were about 18.6 FPS for S3 hybrid
180 degrees/B40 and 50-51.5 FPS for P4 DIRECT; these numbers are not a new
hardware qualification of the production defaults.

Known watchdog investigations remain open. This promotion does not apply the
separate SDK restart-order correction or claim to fix the P4 idle watchdog.
Private crash captures and investigation artifacts are not part of this update.
