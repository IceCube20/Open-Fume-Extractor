# RGB copy A/B trial

Experimental S3 RGB 800x480 image: `1.4.75RC-CopyTrial`.
Not a production release or a proven speed improvement. Nothing is flashed by
the preparation/build script.

## Invariants

- 80 MHz PSRAM/flash, 180-degree rotation, 16 MHz pixel clock.
- PARTIAL B40 SRAM rendering, 10-line bounce buffers, two PSRAM framebuffers.
- Same font cache, deferred damage and IRQ-based handoff as ScheduleTrial.
- Detailed LVGL profiler disabled in both copy modes.
- No additional tile buffer or allocation during rendering.

## Comparison

The default `bulk` path rotates the exclusively owned SRAM tile in place, then
copies its rows using SDK `memcpy`. Full-width tiles use one contiguous copy.
The `direct` path is the existing fused reverse-read/forward-write copy. Both
produce the same RGB565 pixels; native tests cover odd widths, alignments,
inversion and untouched guards. Neither path writes the visible framebuffer.

In the serial console:

```text
rgbcopy bulk
```

Run System > Benchmark on the display, save its serial result, then:

```text
rgbcopy direct
```

Repeat the same benchmark. Ideally repeat bulk/direct once more. Check that
both retain the clean scrolling image. `rgbcopy` without an argument reports
the current choice. Selection is RAM-only and cannot change during a benchmark
or an update. All selection accesses use the GUI diagnostic lock.

`RGB COPY` reports rotation plus framebuffer-store time only, excluding dirty
repair, bookkeeping and handoff wait. Existing benchmark `copy` timings still
include those additional operations. Do not compare the two as equivalent.

## Build

```text
python tools/benchmarks/prepare_rgb_render_trial.py --copy-trial --build
python tools/benchmarks/prepare_rgb_render_trial.py --copy-trial --check
```

Artifacts and verification hashes are in `firmware-tests/DisplayRgbCopyTrial`.
The separate ScheduleTrial image remains the rollback. Do not enable the
withdrawn 120 MHz experiment or bypass its SDK hardware checks.
