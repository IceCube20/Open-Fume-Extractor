# ELECROW P4 RGB pipeline trial

Isolated `1.0.31RC-PipelineTrial`, based on the archived P4 `1.0.30RC` source.
Not a production release; no P4 hardware validation or FPS gain claimed.
The production P4 and S3 folders, installed SDKs and existing binaries stay intact.

The confirmed rendering changes have since been promoted to normal S3
`1.4.77RC` and P4 `1.0.34RC`, without the trial controls or added timing recorder.
See [normal RGB rendering](../../docs/RGB-Rendering.md). Legacy sketch/driver/build
inputs are retained under `baselines/rgb-rendering` so these historical trial
generators do not accidentally apply old patches to the promoted renderer.

Ported from the S3 experiment: two PSRAM framebuffers, exact deferred damage
repair, IRQ semaphore wake, overlap of the next SRAM tile with the preceding
handoff, and the original-font A8 cache. The same handoff header is used on both
targets. Timeout/submit failure prevents further framebuffer writes. All direct
GFX writers acquire and repair first, including sparse writes and full flushes.

## P4-Specific Constraints

- ELECROW CrowPanel Advanced 5-inch RGB/ST7262, not MIPI/DSI.
- Original rotation 0, 24 MHz pixel clock, 20-line bounce buffers and P4 pinout.
- Owner's running B60 SRAM tiles, descending fallback with unchanged RAM reserve,
  PSRAM widget base pool and 128-byte alignment policy.
- Installed PRE-V3 high-performance SDK: CPU 360 MHz, PSRAM 200 MHz, flash 80 MHz,
  L2 256 KiB / 128-byte lines. No overclock or SDK installation is performed.
- Owner's running PPA fill/image renderer, bounded adaptive 1..2 ms LVGL handler
  service, unchanged PPA/BLE/WiFi/OTA implementations and partition CSV.
- Native USB and UART0 receive sync/copy statistics via the P4 debug logger.

Reviewed driver: [ESP-IDF b774170ff46, RGB bounce refill](https://github.com/espressif/esp-idf/blob/b774170ff46c393eeb5e495ea37936038d3f4f4f/components/esp_lcd/rgb/esp_lcd_panel_rgb.c#L843).
The old frame's final bounce chunk is copied before `bb_fb_index` selects the
submitted index and the completion callback runs. The helper snapshots after
submission and requires a newer epoch before reusing the old framebuffer. This
contract is for bounce mode, not the direct-DMA or MIPI callbacks. The build
rejects a different pinned SDK commit until that contract is reviewed again.

Rotation 0 uses direct forward tile copies, bypassing direct-GFX base repair so
the deferred tracker can skip pixels that LVGL already redrew. Rotation 180
retains the fused direct path. Pixel/guard tests cover both orientations.

## Build And Compare

```text
python tools/benchmarks/prepare_p4_rgb_pipeline_trial.py --build
python tools/benchmarks/prepare_p4_rgb_pipeline_trial.py --check
```

Sketch: `tools/benchmarks/DisplayP4PipelineTrial`.
Artifacts/hashes: `firmware-tests/DisplayP4PipelineTrial`.
FQBN: `ofep4:esp32:ofep4:Renderer=ppaimage,UploadSpeed=921600`.
Do not flash this P4 image to the S3 display. Initial USB installation requires
the correct P4 display and port; bootloader offset is 0x2000, not the S3's 0x0.

The default is `rgbpipeline overlap`. Run System > Benchmark, then select
`rgbpipeline sync` and repeat. `rgbcopy direct` is the only supported copy mode.
Both modes retain synchronized double buffering; this is not a switch back to
the production single-buffer drawing path. Compare each mode on the same board,
check scrolling quality and synchronization failures, and repeat before release.
Wait-counter definitions are documented in `RgbPipelineTrial.md`; benchmark
finish drains queued work before measuring elapsed time. Changes are RAM-only.

## Small-Fill A/B Trial

The user's 1.0.31 measurements were 28.4 FPS with overlap and 28.3 FPS with
synchronous submission, both without the previous scrolling artifact. This is
not a meaningful P4 FPS gain from overlap. Exclusive tile copying took about
4.6 ms/frame in both modes. Keep these as the rollback baseline, not a claim
about improvement versus the older production renderer.

Optional isolated `1.0.32RC-PpaFillTrial` compares the original LVGL PPA
selection with CPU drawing for small, clipped fills:

```text
python tools/benchmarks/prepare_p4_rgb_pipeline_trial.py --fill-trial --build
python tools/benchmarks/prepare_p4_rgb_pipeline_trial.py --fill-trial --check
```

Sketch: `tools/benchmarks/DisplayP4PpaFillTrial`.
Artifacts/hashes: `firmware-tests/DisplayP4PpaFillTrial`.
This does not overwrite the 1.0.31 delivery, production sources or installed LVGL.

The selector wraps the reviewed LVGL 9.6.0 `ESP_PPA` evaluator after `lv_init()`.
It delegates to that evaluator and restores its preference for small fill tasks,
letting the existing software unit choose them. Images and unsupported tasks
retain the original selection. No CPU fallback is inserted after PPA cache
maintenance, and no new task, draw buffer or per-frame allocation is introduced.
Missing PPA/software units leave the original renderer intact. Different LVGL
versions or asynchronous draw configurations are rejected at compile time.

Default threshold: 2048 pixels, inclusive, using `task.area` intersected with
`task.clip_area`. Serial commands (GUI-locked, RAM-only):

```text
ppafill 0       # Original PPA selection
ppafill 2048    # Small fills on CPU
ppafill 8192    # Optional larger cutoff
ppafill         # Current selection
```

Keep `rgbpipeline overlap` fixed while comparing. Run the same System >
Benchmark after each selection, ideally repeat in reverse order. Mode changes
are rejected during benchmarks/updates and drain pending display handoffs.
`P4 FILL EVAL` counters reset with benchmark counters and report evaluation
decisions, not physical DMA operations. Size bins are cumulative. The existing
`P4 RENDERER` PPA hardware counters remain lifetime counters. Check FPS, CPU,
sync failures and visual quality together; no FPS gain is assumed in advance.

Checks:

```text
python -m unittest tools.tests.test_p4_rgb_pipeline_trial tools.tests.test_rgb_render_trial
powershell -NoProfile -File tools/tests/display_hybrid_native/run_p4_ppa_fill_selector.ps1
```

## Confirmed 1.0.32 Baseline

Retained application: `firmware-tests/DisplayP4PpaFillTrial/DisplayP4PpaFillTrial.ino.bin`.
SHA-256: `1f31e6c9e86f080f19ce2302f874b5810a851411712acede79c3d17aff6ff3b0`.
Source remains in `tools/benchmarks/DisplayP4PpaFillTrial`, with generated-file
hashes in its manifest and binary/ELF hashes in the delivery verification record.
No installed LVGL, production source, SDK or 1.0.32 artifact is changed by the
next experiment. `--fill-trial --verify` rechecks this rollback baseline.

The user's repeated measurements (same board, overlap mode, B60) were:

| Runtime selection | Benchmark FPS | CPU peak | RGB sync failures |
| --- | --- | --- | --- |
| `ppafill 65536` | 30.1, 30.2 | 47%, 46% | 0, 0 |
| `ppafill 0` | 28.4 | 45% | 0 |

All accepted benchmark fills moved to CPU at 65536. The user explicitly
confirmed that scrolling remains ghosting-free. This validates this workload,
not every screen or an unattended long-run test. IMPORTANT: the 1.0.32 binary
still boots with cutoff 2048; the proven cutoff 65536 must be selected again
after reboot. It is the default in the separate 1.0.33 timing experiment.

## Lightweight Timing Experiment

`1.0.33RC-TimingTrial` uses the confirmed handoff and cutoff 65536 unchanged.
Build with `--timing-trial --build`, check with `--timing-trial --verify`.
Source and delivery directories are `DisplayP4TimingTrial`; 1.0.32 stays intact.

This does NOT enable the full LVGL profiler or modify installed LVGL. Linker
wrappers time the existing software fill/label/letter/border/shadow/image/layer/
arc/line/triangle/mask/blur calls without modifying arguments or drawing.
The existing PPA diagnostic wrappers additionally observe hardware-call wall
time. Both PPA linker wraps remain enabled. Header/target ABI checks and actual
link-symbol checks guard the selected LVGL 9.6.0 configuration.

A fixed-depth, allocation-free recorder measures only during the benchmark and
inside its timer-handler calls. Nested operations have inclusive AND exclusive
time, avoiding double counting. A task-identity gate ignores wrapped calls from
other FreeRTOS tasks before touching recorder state. `handler other` is the handler's uninstrumented
remainder, NOT proof of a cache or layout bottleneck. `flush` includes framebuffer
acquisition/copy/repair/submission; existing RGB sync/copy statistics provide its
subdivision and must NOT be added to it again. Times include interrupts,
preemption and measurement overhead; they are not exclusive CPU utilization.

The measurement window is armed from the button callback and begins on the next
GUI service iteration after draining pending handoffs. Cancellation invalidates
old scopes safely. Clock rollover, nesting, depth overflow, cancellation, and
64-bit aggregation have native tests. Calls outside a measured handler are
counted separately rather than silently attributed to handler time.

Serial commands (GUI-locked, RAM-only, no change during a benchmark/update):

```text
rgbtiming on    # Default; then run System > Benchmark
rgbtiming off   # Same draw paths, no extra timing-clock reads; repeat benchmark
```

Send the complete `DISPLAY BENCHMARK`, `P4 TIME`, and RGB sync/copy blocks.
Compare on/off to quantify recorder overhead before claiming further FPS gains.
This version is diagnostic; no new FPS gain is claimed.

## Phase Timing Experiment

`1.0.35RC-PhaseTrial` retains the 1.0.33 renderer and adds benchmark-only
measurements for layout, task creation/finalization, dispatch, draw-buffer cache
maintenance, object events and LVGL memory calls. It does not change the normal
S3 1.4.77RC or P4 1.0.34RC firmware folders.

```text
python tools/benchmarks/prepare_p4_rgb_pipeline_trial.py --phase-trial --build
python tools/benchmarks/prepare_p4_rgb_pipeline_trial.py --phase-trial --verify
```

Delivery: `firmware-tests/DisplayP4PhaseTrial`. The application filename remains
`DisplayP4TimingTrial.ino.bin`. This variant deliberately reuses the mutable
`tools/benchmarks/DisplayP4TimingTrial` sketch and `p4-timing-trial` build cache.
Consequently, 1.0.33 checks against that working sketch require regenerating
1.0.33 first. Its original sources and binaries are preserved and hash-checked
in `firmware-tests/DisplayP4TimingTrial/reference-1.0.33RC-TimingTrial.zip`.

All added wrappers forward the exact arguments and return values, including
allocation failures. They use a fixed-depth recorder without per-frame
allocations. GNU linker wrapping cannot intercept every same-translation-unit
call: finalization can include internal dispatch, for example. Interpret the
exclusive ledger as measured categories, not pure scheduler/cache costs.
Inclusive categories overlap and must not be summed. Unclassified time can
still contain unwrapped work, preemption and measurement overhead.

The test-only serial command `rgbbench` opens and starts the existing 12-second
benchmark under the GUI lock. Developer mode is required; commands are rejected
while a benchmark or update is active. The recorder is armed on the following
GUI iteration, just as when using the benchmark button.

For complete serial captures without resetting or flashing the display:

```text
python tools/benchmarks/capture_p4_benchmark.py --port COM15 --mode on --log tools/tests/build-checks/p4-timing-trial/phase-on.log
python tools/benchmarks/capture_p4_benchmark.py --port COM15 --mode off --log tools/tests/build-checks/p4-timing-trial/phase-off.log
```

The helper requires the exact PhaseTrial firmware before issuing commands and
waits for the complete benchmark and RGB-copy report. Compare on/off on the
same screen and repeat to assess instrumentation overhead. These are diagnostic
measurements, not a claimed FPS improvement.

### COM15 Measurement, 2026-12-13

Built/linked and flashed only application + OTA selection on the identified P4
rev 1.3, MAC `e8:f6:0a:e2:51:c1`; live partition table matched. Bootloader,
partitions and NVS were retained. Application SHA-256:
`fdb6d9c33bdb6d9eff829b1421d925c29a59d567240461cc0f5e6f62b53babfc`.

Repeat measurements: timing on 28.3 / 28.3 FPS; off 28.7 / 28.6 FPS. All runs
reported zero RGB synchronization failures. These are diagnostic overhead
comparisons, not an FPS improvement versus 1.0.33 under historical conditions.

The two usable enabled runs measured, per frame (exclusive wall time):

| Phase | ms/frame |
| --- | --- |
| Flush, including acquire/copy/repair/submit | 12.66 / 12.80 |
| Software fills | 4.09 / 4.04 |
| Software labels | 4.43 / 4.39 |
| Object events, excluding nested wrapped work | 4.98 / 4.93 |
| Task finalization, excluding nested wrapped work | 1.02 / 1.02 |
| LVGL memory calls | 0.86 / 0.87 |
| Layout | 0.10 / 0.05 |
| Unclassified remainder | 4.28 / 4.23 |

Independent copy 4.64 / 4.60 ms/frame and blocking acquire 6.17 / 6.31 ms/frame
are subdivisions of flush, not additional costs. Event timing still includes
paint preparation/style processing and unwrapped work, not only dispatch.

IMPORTANT: the first enabled run had an unusable 0.0-FPS result and implausible
multi-million-ms duration counters; preserve `phase-on.log`, do not average it
into results. A later serial status showed uptime reset to 3 seconds. The owner
confirmed no manual restart. No panic/reset-reason log was captured, so neither
the cause nor a relationship to the timing anomaly is established. This trial
is NOT approved as a stable replacement for the confirmed normal firmware.

`phase-on-observed.log` captured a later complete benchmark plus 45 seconds
without another reset (uptime 170 -> 228 seconds); a subsequent status showed
270 seconds and GUI stack reserve 9500 bytes. This short observation does not
exclude intermittent resets. Logs remain in `tools/tests/build-checks/p4-timing-trial`.
The capture helper's optional `--observe-seconds 45` retains post-benchmark
output and rejects observed restarts/panics or a zero-FPS benchmark.

## Bounded SRAM Tile Experiment

`1.0.36RC-TileTrial` keeps the same clocks, framebuffer ownership, rotation,
fonts and PPA selection. Build/check with `--tile-trial --build` / `--tile-trial
--verify`. Delivery: `firmware-tests/DisplayP4TileTrial`; the mutable sketch and
cache are shared with the timing variants. Older delivery directories remain
intact, but checks against the working sketch/cache require regeneration.

It attempts 80, 76, 72, 68, 64, 60 and the existing descending fallback sizes.
The original radio/runtime allocation guard is retained and strengthened by a
48-KiB allowance for GUI/bus/WiFi stacks, UI objects and metadata created later.
An initial hardware probe with 32 KiB still fell below the runtime reserve
after startup; no larger-tile benchmark was run with that allocation.
The allowance was increased before the comparison. B80 is not
guaranteed: it costs 32,000 additional internal bytes versus B60. No SDK buffer
counts, memory reserves, task stack sizes or PSRAM/flash clocks are reduced.

One aligned SRAM allocation is retained for all A/B runs; the initial active
LVGL size is at most B60. Serial `rgbtiles` reports the physical capacity;
`rgbtiles 60`, `64`, `68`, `72`, `76` or `80` changes only the active view into
that allocation. Requests beyond capacity, insufficient runtime reserve,
non-developer mode and benchmark/update activity are rejected. Switching is
GUI-locked, drains pending RGB handoffs and invalidates the active screen.
It allocates/frees nothing and leaves both PSRAM framebuffers untouched.

Timing defaults off to compare tile sizes fairly. Optional `rgbtiming on` still
works for diagnosis. The startup and status/heap logs print `esp_reset_reason()`
so the unexplained reset can be classified if it repeats. No normal firmware
folder or installed SDK/LVGL is edited by this experiment.

Example, only if `rgbtiles` reports at least 80 lines of capacity:

```text
python tools/benchmarks/capture_p4_benchmark.py --port COM15 --firmware 1.0.36RC-TileTrial --mode off --tiles 60 --observe-seconds 30 --log tools/tests/build-checks/p4-timing-trial/tiles-60.log
python tools/benchmarks/capture_p4_benchmark.py --port COM15 --firmware 1.0.36RC-TileTrial --mode off --tiles 80 --observe-seconds 30 --log tools/tests/build-checks/p4-timing-trial/tiles-80.log
```

Use the actually available larger size, repeat in reverse order, and check FPS,
CPU, free/minimum internal RAM, sync failures, MCU link and scrolling quality.
Do not treat a fallback-size run as a B80 result or a short run as a stability
approval. Production remains on the previously confirmed B60 policy.

### Tile Results, 2026-12-13

Final application SHA-256:
`b3cda4e0127aec2d32399632851d678a96fccdb8ef3713c1138a689a0ec5853d`.
Flashed on the same COM15 P4 rev 1.3, retaining bootloader, partitions and NVS.
With the corrected late-startup allowance, capacity was B64: B80 did not fit
within the guarded internal SRAM budget and was NOT benchmarked.

One continuous serial connection captured B60/B64/B64/B60, timing off, with
15 seconds of post-benchmark observation each. Log:
`tools/tests/build-checks/p4-timing-trial/tiles-abba.log`.

| Run | Active lines | FPS | CPU peak | RGB sync failures | Tiles/frame |
| --- | --- | --- | --- | --- | --- |
| 1 | 60 | 29.1 | 46% | 0 | 5.1 |
| 2 | 64 | 28.5 | 44% | 0 | 5.1 |
| 3 | 64 | 28.3 | 44% | 0 | 5.1 |
| 4 | 60 | 29.3 | 46% | 0 | 5.1 |

No FPS gain or reduction in reported tile count was observed. Do not promote
the larger allocation to production. B60 remains the normal firmware policy;
the experimental board was left at B60 with timing off (physical allocation
still B64 in this diagnostic binary). Existing normal firmware files were not
changed or rebuilt.

Uptime advanced 170 -> 279 seconds without a restart; the MCU stayed online.
Internal free memory was about 113 KB and recorded minimum 107220 bytes, above
the 106496-byte runtime reserve. The retained reset reason was 1 from startup;
this does not explain the earlier 1.0.35 restart. Scrolling quality still needs
human confirmation and this short measurement is not a long-run stability test.

The capture helper accepts repeated `--tiles` arguments for an ordered series
on a single connection, for example `--tiles 60 --tiles 64 --tiles 64 --tiles 60`.
Only port opening has a bounded retry for transient USB re-enumeration; rejected
commands and failed benchmarks are never retried automatically.

## No-Op Drawing Notification Experiment

`1.0.37RC-EventTrial` returns to the original B60 allocation policy, with the
same clock settings, fonts, widget geometry, PPA selector and RGB synchronization.
Build/verify with `--event-trial --build` / `--event-trial --verify`. Delivery:
`firmware-tests/DisplayP4EventTrial`. The shared working sketch/cache is mutable;
existing trial deliveries and the exact archived 1.0.33 reference remain intact.

This is not a descriptor/style cache. It bypasses only three proven no-op
notifications: `DRAW_MAIN_BEGIN`, `DRAW_POST_BEGIN`, `DRAW_POST_END`. Eligibility
is checked on every call: exact base-object or label class, non-null layer,
zero object event descriptors, no bubbling/trickling, and current GUI ownership.
Any custom class, callback (including preprocess/ALL), unknown event or other
task takes the original path. Callback additions/removals need no cache
invalidation. Object assertions, event trace logging and profiling disable the
shortcut. It allocates no heap memory and retains original arguments/results
on every forwarded call.

`DRAW_MAIN`, `DRAW_MAIN_END` (including blur), `DRAW_POST` (including scrollbars
and post borders), cover checks, input, style/layout, deletion and animation
events are never skipped. Reviewed LVGL 9.6.0 source hashes for object, label,
object-event and generic-event implementations are checked before preparation
and after build. A changed implementation requires an explicit new review;
installed LVGL/SDK files are never edited.

The fast path and detailed timing both default off. `p4events on|off` is
GUI-locked, RAM-only, drains pending handoffs and rejects changes during
benchmarks/updates or outside developer mode. It is not enabled in normal
firmware. Benchmark-only counters report examined/skipped/forwarded calls;
they do not imply a performance gain or pixel validation on their own.

```text
python tools/benchmarks/capture_p4_benchmark.py --port COM15 --firmware 1.0.37RC-EventTrial --mode off --events off --events on --events on --events off --observe-seconds 15 --log tools/tests/build-checks/p4-timing-trial/events-abba.log
python -m unittest tools.tests.test_p4_event_trial tools.tests.test_p4_benchmark_capture
powershell -NoProfile -File tools/tests/display_hybrid_native/run_p4_event_fast_path.ps1
```

Native tests exercise 720 modeled event cases in normal, assertion and profiler
configurations: original return values and draw/blur/scrollbar/input effects,
custom callbacks/classes, flags, null arguments and task ownership. These are
dispatch-contract tests, not real-LCD pixel screenshots. Actual target syntax
checks cover the installed LVGL types/ABI. Hardware FPS, skipped counts, RAM,
reset observation and human scrolling-quality confirmation are required before
any promotion to normal firmware.

### Event Results, 2026-12-13

Application SHA-256:
`e8f772da7348a1f8720f1693630fb446ef38b035eca098a37b0afb5be9a90755`.
Flashed on the identified COM15 P4 rev 1.3, MAC `e8:f6:0a:e2:51:c1`, retaining
bootloader, partition table and NVS. A live partition comparison passed.

`events-abba-warmup.log` in `tools/tests/build-checks/p4-timing-trial` contains
one predeclared off-mode warm-up (28.3 FPS, excluded from comparison), followed
by off/on/on/off over one continuous serial connection. Detailed timing was off;
each run included 15 seconds of post-benchmark observation.

| Mode | FPS | CPU peak | Notifications skipped | RGB sync failures |
| --- | --- | --- | --- | --- |
| Off | 28.4 | 46% | 0 | 0 |
| On | 28.3 | 46% | 46748 | 0 |
| On | 28.3 | 46% | 46695 | 0 |
| Off | 28.3 | 46% | 0 | 0 |

The shortcut is active and avoids about half the forwarded GUI event calls,
but there is no measurable FPS/peak-CPU gain in this workload. Do not promote
it to normal firmware based on call-count reduction alone.

An additional instrumented off/on pair is retained in
`events-timing-off-on.log`: exclusive event time 5.213 / 5.072 ms/frame, total
handler time 32.571 / 32.581 ms/frame, and 28.3 FPS in both modes. The small
0.141-ms event-time difference is a single-pair observation, not a calibrated
CPU-time saving; total measured handler time did not improve. More detailed
style/draw-descriptor profiling is needed before a broader optimization.

Uptime advanced 40 -> 329 seconds through both series without a reset; MCU
remained online and all RGB synchronization failure counters stayed zero.
Internal free memory was about 119 KB, minimum 112932 bytes. This is a short
observation, not a stability approval or a physical scrolling-quality check.
The normal S3/P4 sources remain unchanged. The experimental fast path and
timing are both returned to off after measurement; B60 remains selected.
