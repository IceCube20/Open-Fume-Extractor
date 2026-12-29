# S3 Hybrid Tile Fallback: 1.4.97RC

Included in release 2.2.9RC. The owner confirmed mode 8 survives restart with
a requested 40-line tile using 36 actual lines on the tested S3 display.
Only `Module/DisplayModule_800x480` changes. MCU, P4 display, clocks, orientation,
framebuffer ownership and coordinated discovery stay unchanged.

## Observed Behavior

The remote MCU CLI reported `RENDER saved=8`, but after restarting the S3 RGB
display reported render 0 again. Modes 1-4 reportedly worked. In render 0 the CLI
showed `requested=40` and an actual 36-line SRAM tile.

`RENDER saved` is printed only after a successful NVS write. Modes 1-4 use native
LCD buffers without the hybrid SRAM tile. The code had an inconsistent failure
path: PARTIAL could select a smaller tile when 40 lines did not fit, whereas
HYBRID stopped allocation and triggered the guarded fallback to mode 0.

This is a matching, host-reproduced failure path, not a confirmed diagnosis of
the physical boot without its `TILE`/`S3 RENDER STOP` serial log. Other hybrid
startup failures can still legitimately trigger the guard.

## Correction

The saved tile setting is a target/upper bound. If it cannot be allocated, both
PARTIAL and HYBRID try smaller existing SRAM sizes, never a larger one. For
example, render 8 can use B36 or B32 with a requested B40 while keeping render 8
and its saved selection. The target itself is not overwritten. CLI output shows
requested and actual sizes separately.

The existing 104-KiB runtime/112-KiB startup reserve and aligned internal-RAM-only
allocator are unchanged. No PSRAM tile substitution is introduced for HYBRID.
If no safe tile fits, startup still fails closed. The unconfirmed NVS marker,
first-frame check, asynchronous handoff check and fallback renderer remain intact.

## Test

Build/update only the S3 RGB display to 1.4.97RC. Select `render 8`, wait for the
display to finish restarting and reconnect, then query `render` again. It should
retain mode 8 with the actual available SRAM tile. Repeat a normal reboot to
check persistence. An immediate CLI request during startup can have no reply.

For a comparison on existing firmware, `tile reset` (also `tile auto`) stores
automatic sizing and restarts the display. After it reconnects, select `render 8`.
This avoids the old exact-B40 failure path without changing memory reserves.

`python tools/tests/s3_tile_native/run.py` exercises the production CLI command,
NVS store/load/guard, early reservation and real allocation policy with fake
memory/Preferences. Cases cover B40/B36/B32/B8, fragmented SRAM, requested upper
bounds, automatic B36, both reserves, successful confirmation, OOM fallback and
NVS/update refusal. This is not a full ESP build or a hardware test.
