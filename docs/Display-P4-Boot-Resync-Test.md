> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# P4 boot-resync comparison: 1.0.42RC

The owner reproduced the horizontal shift by running `rgbresync` in an
initially aligned PARTIAL mode 0. Native modes 2, 3 and 4 were shifted after
boot; the native boot-confirmation block also issued a forced DMA restart.

This source-only comparison removes **only that boot restart**. The first-frame
checks, triple-buffer drain, NVS boot confirmation and 40 ms settling delay are
retained. Default mode 4 (TRIPLE_DIRECT), framebuffer ownership, VSYNC/completion
handling, PPA policy, 24 MHz pixel clock, 20-line bounce buffers, panel timings,
0/180-degree selection and touch mapping are unchanged.

Build and flash the normal `Module/DisplayModule_P4_800x480` sketch yourself.
No firmware image or upload was produced for this comparison.

1. Use `render 4` if another mode is currently saved. It saves the choice and
   restarts the display. Without a saved choice, the default is already 4.
2. Check for `RENDER: native boot confirmed; boot DMA resync skipped`.
3. Before any manual resync, inspect both screen edges, scroll and compare the
   same FPS workload as before. About 50 FPS is a target to verify, not a result
   claimed by this source change.
4. Test cold starts and live 0-to-180-to-0 changes. FULL at 180 degrees retains
   its existing performance characteristics.
5. Do not run `rgbresync` during the normal comparison: it deliberately retains
   the old restart path and can reintroduce the shift. Reboot after such a test.

The shared S3 renderer and its boot sequence are not changed. Correct alignment
in mode 4, sustained FPS and long-term stability still require the owner's
on-device check; this change does not establish a general SDK defect.

The owner subsequently confirmed correct alignment in render 4 after a cold
start and live 0-to-180-to-0 changes. The 0-degree benchmark reached 50.48 FPS.
The separate 180-degree FULL result was 28.94 FPS, including about 10.05 ms/frame
of rotation. The [1.0.43RC copy test](Display-P4-Rotation-Copy-Test.md) targets that
cost without restoring the forced boot-resync.
