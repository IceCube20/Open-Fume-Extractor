> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# RGB Render Diagnostic Trial

Separate `DisplayRgbRenderTrial` image for the JC8048W550 ESP32-S3 display.
This measures the current renderer; it does not claim a performance gain.
Production sources, installed SDKs and private settings remain unchanged.

## Baseline

The supplied 1.4.67RC benchmark reports:

- 19.8 LVGL FPS; theoretical panel scan rate 39.0 Hz.
- 8.1 tiles/frame, 40-line internal-SRAM draw buffer, 4.65 MPix/s.
- Handler average/max 47.7/59.5 ms per call.
- Copy average/max 1.9/3.5 ms per tile, approximately 15.4 ms per frame.
- CPU 57%; maximum MCU update gap 306 ms in this workload.

Handler measurements include flush time. They are not independent render time.
The handler call count also need not equal the frame count.

The startup log shows 111468 bytes free after allocating the 40-line draw buffer.
The existing runtime reserve is 104 KiB. An additional four lines need 6400 bytes,
leaving 105068 bytes, below that reserve. Eight more lines need 12800 bytes,
leaving 98668 bytes. A larger tile alone would therefore fall back; this trial
does not lower the WiFi/runtime reserve to force a larger allocation.

## Configuration

1.4.70RC-RenderTrial retains PARTIAL rendering, 180-degree image/touch, 40-line
internal draw buffer, 10-line bounce buffers, 16 MHz PCLK and 80 MHz Flash/PSRAM.
Only benchmark instrumentation is enabled. Its samples distinguish layout,
object traversal, rendering, text, blending, input and framebuffer copy.
Profiling categories are inclusive/overlapping and must not be added together.
Instrumented FPS must not be compared as a production speed improvement.
Sampling is disabled during normal use and cancelled for OTA/screen changes.

## Build And Test

```
python tools/benchmarks/prepare_rgb_render_trial.py --build
python tools/benchmarks/prepare_rgb_render_trial.py --check
python -m unittest discover -s tools/tests -p test_rgb_render_trial.py
```

Output: `firmware-tests/DisplayRgbRenderTrial`. Nothing is flashed automatically.
Use the normal 80 MHz SDK, not the withdrawn 120 MHz image or its bootloader.
After explicit installation, run System -> Benchmark once and retain the
`DISPLAY BENCHMARK` and all `LVGL DIAG` lines. Require `hooks=OK`, `errors=0`.
The next performance change should target the measured dominant category and
be evaluated in a separate non-instrumented A/B build.

## First Hardware Capture And Font Trial

The 80 MHz diagnostic image booted successfully on COM8. The next benchmark
reported 223 frames over 12022 ms, hooks OK, errors 0 and 18.5 instrumented FPS.
Inclusive times per frame: refresh 50.42 ms, layout 0.14 ms, render 50.19 ms,
draw tasks 14.89 ms, text 10.10 ms, object redraw 31.17 ms and copy 15.12 ms.
Input averaged 0.43 ms with a 0.65 ms maximum. These nested scopes do not isolate
object bookkeeping from child drawing and must not be summed or treated as CPU
exclusive times. The 18.5 FPS cannot be equated to an uninstrumented regression.

The next candidate, 1.4.71RC-FontTrial, uses the existing pixel-preserving A8
glyph cache in PSRAM for the original 14 px font. No fonts are replaced and no
SRAM reserve, tile size, clock, task priority or graphics-library source changes.
Cache initialization retains the original font on allocation/format failure.

```
python tools/benchmarks/prepare_rgb_render_trial.py --build --font-cache
python tools/benchmarks/prepare_rgb_render_trial.py --check --font-cache
```

The same generated sketch/build path and global options are reused to preserve
the compiled library cache. Only the sketch-local font switch and trial version
change. Output is kept separately in `firmware-tests/DisplayRgbFontTrial`;
its image filename remains `DisplayRgbRenderTrial.ino.bin` for cache reuse.
The baseline image in `firmware-tests/DisplayRgbRenderTrial` is not overwritten.
Before interpreting a hardware result, require the startup message
`LVGL original font cache: ... bytes in PSRAM`, then compare the same benchmark
with the same diagnostic instrumentation and check glyphs/umlauts visually.

Two hardware captures of FontTrial measured 19.4 and 19.2 instrumented FPS,
with text at 8.19/8.17 ms per frame versus 10.10 ms without the cache. Copy
remained about 15 ms per frame. The first run's maximum MCU gap was 1037 ms;
the second was 395 ms. These two short runs do not establish long-term stability.

## Scrolling / Frame Handoff Trial

The supplied video shows doubled scrolling text around 6-10 seconds and clean
text when stationary. That alone cannot distinguish panel response, camera
exposure and tearing. `1.4.72RC-SyncTrial` is a separate A/B experiment, not a
production fix or a promise to eliminate optical ghosting.

It retains the FontTrial configuration and LVGL PARTIAL SRAM tiles. The RGB
driver allocates two PSRAM framebuffers (768000 additional bytes). CPU rendering
targets the non-displayed framebuffer. The last LVGL tile submits that complete
image through `esp_lcd_panel_draw_bitmap`. No transfer or clock parameters change.

The synchronization contract is specific to the pinned ESP-IDF commit
`2f7dcd862a`, `components/esp_lcd/rgb/esp_lcd_panel_rgb.c`: in bounce mode,
`lcd_rgb_panel_fill_bounce_buffer` updates `bb_fb_index = cur_fb_index` at the
frame boundary BEFORE `on_frame_buf_complete`. The task samples the protected
completion counter AFTER submission and waits for a later callback. Older
events, including events during submission, cannot release the old buffer.
Do not substitute the VSYNC callback: it does not acknowledge buffer ownership.

Once released, only dirty row spans are copied into the old buffer to preserve
unchanged pixels for the next partial refresh. Copies/waits/logging stay in the
GUI task; the callback only increments a counter under a short ISR spinlock.
A submission error or 150 ms event timeout stops framebuffer writes rather than
reusing a buffer with unknown ownership. A reboot or restoration is then needed.
This trial adds about 1920 bytes for its task-only dirty map, plus small state;
it does not relax the existing SRAM/WiFi reserve. Allocation failure must fail
initialization, not silently revert to unsynchronized writes.

```
python tools/benchmarks/prepare_rgb_render_trial.py --build --page-flip
python tools/benchmarks/prepare_rgb_render_trial.py --check --page-flip
python -m unittest tools.tests.test_rgb_render_trial
powershell -NoProfile -File tools/tests/display_hybrid_native/run_rgb_page_flip.ps1
python tools/tests/check_rgb_page_flip_board.py
```

Output: `firmware-tests/DisplayRgbSyncTrial/DisplayRgbRenderTrial.ino.bin`.
The filename/build path intentionally stays unchanged to reuse compiled library
objects. FontTrial and production firmware are not overwritten or auto-flashed.
P4 sources are unchanged until this controlled S3 comparison is evaluated.

Hardware acceptance: confirm `RGB panel: SYNC double PSRAM framebuffer`, normal
image/touch orientation and sufficient free SRAM. Compare the same scrolling
gesture and benchmark against FontTrial (19.2-19.4 diagnostic FPS). Retain
`DISPLAY BENCHMARK`, `LVGL DIAG` and `RGB SYNC` lines. The latter reports lifetime
flip count, failures, average wait/mirror time and mirrored KiB per flip. Existing
flush/handler timings now include the handoff wait and mirror; they no longer
measure just the original tile copy. Extra copying and waiting can reduce FPS.
Reject on shifts, stale regions, `RGB SYNC STOP`, reset, memory pressure, or
unacceptable responsiveness; restore the separate 80 MHz FontTrial image.

### Initial Installation, 2026-12-12

The full image linked successfully (2200752 application bytes), SHA-256
`4c41d0eb7ddc5c487d789648e6c33f777b39089f4068a7efb0613b82d36359aa`.
Artifact hashes were rechecked; bootloader, partitions and boot_app0 are identical
to the working FontTrial. After explicit approval, COM8's S3 identity was checked
and the four normal image segments flashed with verification. NVS was untouched.
The serial port was closed after a 22-second boot capture.

The capture confirms the double-framebuffer startup marker, 80 MHz PSRAM,
40-line internal draw buffer, 17608-byte font cache and running GUI/bus tasks.
Free internal RAM was 109084 bytes before LVGL initialization and 108036 after;
the largest block after LVGL was 45044 bytes. No panic or RGB SYNC STOP appeared
in that short capture. This confirms boot only, not visual tearing elimination,
benchmark performance, OTA behavior or long-term stability. The visual A/B and
benchmark comparison are still pending. Native helper tests passed 1000 partial
flips and failure paths; the real S3 SDK helper syntax check passed; the Python
suite passed 526 tests with one skip.

## Deferred Damage Trial

The subsequent 1.4.72 hardware report confirms that the visible scrolling
ghosting disappeared, but the diagnostic benchmark fell to 10.8 FPS (130 frames,
12009 ms, hooks OK, errors 0). Refresh was 89.04 ms/frame, text 8.40 ms and the
flush scope 55.79 ms/frame including wait/mirror. The lifetime sync counters
reported 220 flips, zero failures, 14.15 ms wait and 18.34 ms mirror per flip,
335.5 KiB mirrored per flip. Lifetime averages are not benchmark-only averages.

`1.4.73RC-DeferredTrial` retains the same double-buffer ownership handshake and
uses the previous frame's dirty rows as pending work on the released buffer.
During the next refresh, LVGL writes fully composited SRAM tiles into that
non-displayed buffer. Before submission, only previous changes NOT covered by
the new tiles are copied from the still-immutable front buffer. The released
buffer may be stale between refreshes; it is never submitted in that state.

Coverage is exact at pixel granularity, including disjoint regions in one row.
Bounding-box subtraction is unsafe because it would skip gaps not redrawn by
LVGL. A single 51840-byte allocation in PSRAM contains the coverage bits and
previous/current row spans. It replaces the old embedded row map, adds no
per-frame allocations, and fails initialization if unavailable. Direct GFX
pixel/rectangle/bitmap drawing repairs its base image before writing, so sparse
or transparent drawing followed by a full-damage flush cannot hide stale pixels.

The bitmap is cleared and current row damage promoted after each successful
handoff. These bookkeeping costs are measured separately. Only the GUI task
accesses this storage; ISR code, framebuffer count, reserve policy, task settings,
font cache, clocks and rotation remain unchanged. Statistics reset with the
diagnostic benchmark, preserving pending damage, ownership and failure counts.

```
python tools/benchmarks/prepare_rgb_render_trial.py --build --deferred
python tools/benchmarks/prepare_rgb_render_trial.py --check --deferred
```

Output is separate: `firmware-tests/DisplayRgbDeferredTrial`. Keep the working
`DisplayRgbSyncTrial` image as the clean-image rollback candidate. Require no
old image fragments on scroll, screen/modal transitions, sparse label changes,
direct GFX/update screens or idle-to-active transitions, and no RGB SYNC STOP.
Compare the same benchmark with `RGB SYNC` and `RGB DEFERRED`: the latter adds
avoided copy bytes and coverage-bookkeeping time. Do not promise recovered FPS
before measuring on hardware. The P4 implementation is not changed by this test.

Local validation includes 7300 deterministic randomized frame sequences at
multiple raster sizes (including 800x480), explicit disjoint gaps, overlap,
empty/full frames, 32-bit word boundaries and clipped/extreme rectangles.
Both eager and deferred handoff modes run 1000 flips, stale-event/rollover and
timeout/submission-failure checks. Deferred allocation failure, sparse direct
GFX followed by full flush, empty refresh after counter reset, unchanged front
buffers and absence of per-refresh allocations are covered. Both helper modes
also pass the actual S3 compiler/SDK callback-ABI syntax check.

### Deferred Installation, 2026-12-12

The final Python suite passed 527 tests with one skip. The full image linked:
2203696 application bytes, SHA-256
`105ba418f08501ea33b34cb258a6be57dbc25f21c5ccd5d03eb46be19d8b7129`.
All delivery hashes were verified, with bootloader, partitions and boot_app0
identical to SyncTrial. After explicit approval and resolution of the COM8
lock, the display's S3 identity was checked and all four normal image segments
flashed with verification. NVS was untouched; the port was closed after capture.

The 22-second boot capture confirms the 51840-byte deferred PSRAM map, double
framebuffer, 80 MHz PSRAM, 40-line SRAM tiles, original font cache and running
GUI/bus tasks. Internal RAM was 111092 bytes before LVGL and 110044 after,
largest block after LVGL 47092 bytes; PSRAM free at the early report 4338852
bytes. No panic or RGB SYNC STOP was observed in that short window. Interactive
LVGL PERF samples are not a controlled benchmark and do not establish an FPS
gain. The user's scrolling-quality and same-workload benchmark results remain
pending; this is not a production or long-term stability approval.

## IRQ Schedule Trial

The user's subsequent DeferredTrial report measured 13.1 FPS (157 frames over
12019 ms), detailed hooks OK, errors 0. Refresh was 73.04 ms/frame, text 8.30 ms,
flush scope 40.29 ms. Benchmark-window sync counters: 157 flips, zero failures,
19.41 ms submit-to-ack wait, 2.23 ms repair, 5.1 KiB copied and 449.2 KiB avoided
per frame; bookkeeping 1.33 ms/frame. CPU peak 45%, observed maximum MCU gap
622 ms. The user explicitly confirmed that scrolling ghosting remained absent.
That is a visual check and one short benchmark, not a long-term stability test.

At 39.02 Hz each scan is about 25.63 ms. Three scans yield about 13 FPS; two
scans about 19.5 FPS. Refresh minus measured wait is about 53.6 ms, already
slightly beyond two scans, before considering service-loop work outside the
refresh scope. Simply removing a wait cannot safely release a scanned buffer.

`1.4.74RC-ScheduleTrial` retains deferred exact damage, two framebuffers, SRAM
tiles, glyph cache, rotation, clocks, transport settings and GUI idle/CLI yield.
It replaces the one-tick polling wait with a statically allocated binary
semaphore signaled by the existing frame-completion ISR. The authoritative
condition remains a strictly later protected completion epoch sampled AFTER
submission. Old queued signals cannot release a buffer. The same 150 ms bounded
deadline and fail-closed write stop remain. The semaphore control block and
handle are explicitly internal DRAM, initialized before callback registration;
no per-frame allocation or callback access to PSRAM metadata is introduced.

Coverage bookkeeping is performed after the post-submit epoch snapshot but
before blocking. It changes only task-owned metadata, leaving both framebuffers
untouched. An interrupt during bookkeeping already satisfies the subsequent
handoff check; taking a fresh snapshot after bookkeeping would waste a frame.
Pointer ownership is still swapped only after confirmation, and failure leaves
the display write target disabled. The GUI's unconditional blocked tick after
service is preserved so lower-priority CLI/idle/watchdog work can still run.

This trial ALSO disables the detailed LVGL profiler hooks. It measures the
normal-speed path with the standard benchmark/flush and sync counters retained.
Consequently, a gain versus the instrumented 13.1 FPS cannot be attributed to
scheduling alone. Build verification requires the profiler-OFF marker and
rejects an ARMED marker. Benchmark-start resets are outside the now-disabled
profiler branch, preserving damage state and lifetime failure counts.

```
python tools/benchmarks/prepare_rgb_render_trial.py --build --scheduled
python tools/benchmarks/prepare_rgb_render_trial.py --check --scheduled
```

Output: `firmware-tests/DisplayRgbScheduleTrial`. DeferredTrial remains the
separate clean-image rollback candidate. Retain `DISPLAY BENCHMARK`, `RGB SYNC`,
`RGB DEFERRED` and `RGB SCHEDULE`. No `LVGL DIAG` capture is expected. In this
mode submit-to-ack wait INCLUDES the overlapped bookkeeping; do not sum them.
`RGB SCHEDULE` separately reports the wall time in the remaining blocking
section. Screen quality, response, repeated runs, bus gaps, update/direct-GFX
paths and stability still need hardware evaluation; recovered FPS are not
promised. P4 and production sources remain unchanged.

All three native helper modes cover 1000 flips, stale epochs/queued wake signals,
wraparound, invalid submission and bounded missing-interrupt timeout. Scheduled
mode additionally checks zero polling calls, IRQ completion during bookkeeping
without an extra frame wait, and failed static-semaphore initialization. The
7300 exact-damage sequences remain unchanged. Actual S3 compiler/SDK callback
and semaphore-API syntax checks pass in eager, deferred and scheduled modes.

### Schedule Installation, 2026-12-12

The final Python suite passed 528 tests with one skip. Post-link verification
initially rejected a generic `1.4.74RC` suffix: production selected its trial
suffix only while detailed profiling was enabled. The generator now explicitly
enables the scheduled-trial suffix independently of profiling. An actual S3
preprocessor check verifies DeferredTrial with profiling and ScheduleTrial with
profiling both OFF and ON. The rejected generic image was never flashed.

The corrected application is 2202208 bytes, SHA-256
`0bcab76481ef1f78786ec70d37e74f9a004c6b46a75c031a3cb8946771365163`.
All delivery hashes, S3 target, full ScheduleTrial version, profiler-OFF markers
and unchanged bootloader/partitions/boot_app0 were verified. After explicit
approval and COM8 availability, the known display identity was checked; all four
normal image segments were flashed with verification. NVS was untouched. The
serial port was closed after the 22-second start capture.

The capture confirms IRQ wake, detailed profiler OFF, deferred PSRAM map, two
framebuffers, 80 MHz PSRAM, 40-line internal tiles and original glyph cache.
Internal RAM was 110996 bytes before LVGL and 109944 after, largest block after
LVGL 47092 bytes; early free PSRAM 4338852 bytes. GUI and transport tasks started.
No panic or RGB SYNC STOP was observed in the short capture. No controlled
benchmark was run in that window. Scroll quality, performance and long-term
stability remain pending; interactive/idle PERF samples are not a benchmark.
