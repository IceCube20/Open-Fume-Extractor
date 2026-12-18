# RGB handoff pipeline A/B trial

Experimental S3 RGB 800x480 image: `1.4.76RC-PipelineTrial`.
Not a production release or a proven speed improvement.

The preceding CopyTrial measured bulk at 13.1 FPS / 18.52 ms exclusive copy
per frame and direct at 14.0 FPS / 15.54 ms. Both recorded zero synchronization
failures, and clean scrolling was confirmed by the user. This trial defaults
to direct copying and retains 80 MHz PSRAM/flash, rotation 180, B40 SRAM tiles,
10-line bounce buffers, 16 MHz pixel clock and two PSRAM framebuffers.

## Ownership

In `overlap` mode the last flush submits the finished PSRAM image and returns
after task-owned damage bookkeeping. LVGL can start drawing the next SRAM tile.
No framebuffer is released at that point. The framebuffer getter and every
direct-GFX writer acquire the released buffer before any PSRAM write, requiring
a callback epoch strictly newer than the post-submit snapshot. Both PSRAM images
stay immutable while waiting. Timeout or submit failure stops further writes.

There is at most one queued image, no new task, no additional framebuffer and no
per-frame allocation. Direct GFX repairs its base before sparse/full-flush writes.
Changing mode drains the queued image. Benchmark start drains before resetting
the window, and benchmark finish drains before measuring elapsed time, so merely
queued frames do not inflate the result.

## Comparison

Run the same System > Benchmark in both modes, preferably alternating twice:

```text
rgbcopy direct
rgbpipeline overlap
```

```text
rgbpipeline sync
```

Selection is RAM-only, protected by the GUI lock and blocked during benchmarks
and updates. `rgbpipeline` without an argument reports the selected mode.
In overlap mode, `RGB SYNC` / `RGB SCHEDULE` wait averages count only blocking
inside buffer acquisition, not total time a frame was queued. The separate
`RGB PIPELINE` line labels that distinction and reports submission CPU time.
Do not treat these as identical timing definitions across modes. `RGB COPY`
continues to measure only pixel copying, excluding acquisition/repair/handoff.
Check scrolling quality as well as FPS and synchronization-failure counts.

## Build

```text
python tools/benchmarks/prepare_rgb_render_trial.py --pipeline --build
python tools/benchmarks/prepare_rgb_render_trial.py --pipeline --check
```

Artifacts and verification hashes: `firmware-tests/DisplayRgbPipelineTrial`.
The preceding CopyTrial image is retained as a rollback. Nothing is flashed by
the build script. Do not enable the withdrawn 120 MHz experiment.
