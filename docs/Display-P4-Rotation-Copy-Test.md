> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# P4 native 180-degree copy test: 1.0.43RC

The owner's mode-4 measurements after the boot-resync fix were:

| Orientation | Completed FPS | Handler minus flush | Pre-submit including rotation |
| --- | ---: | ---: | ---: |
| 0 degrees / DIRECT | 50.48 | 17.20 ms/frame | 0.02 ms/frame |
| 180 degrees / FULL | 28.94 | 21.79 ms/frame | 10.05 ms/frame |

This comparison targets the extra CPU rotation, not the FULL redraw cost.
No on-device speedup is claimed before measuring the candidate.

## Measured Outcome And Default

The owner compared both paths in the same 1.0.43RC build at 180 degrees:

| Backend | FPS | Handler minus flush | Pre-submit including rotation |
| --- | ---: | ---: | ---: |
| SRAM-blocked | 25.21 | 22.50 ms/frame | 14.65 ms/frame |
| Original reference | 28.36 | 22.54 ms/frame | 10.15 ms/frame |

The candidate is slower. These results isolate the regression to the rotation
path rather than a different drawing workload. All submitted frames were
confirmed and the benchmark reports no PPA errors. The exact cache/copy cost
behind the regression is not established by these counters.

**From 1.0.44RC the original reference is the default again.** The blocked path
is retained only as an explicitly selected comparison. On an already flashed
1.0.43RC use `rotcopy reference`; that choice must be repeated after reboot.
The 0-degree benchmarks in this comparison were 48.10 and 48.47 FPS, with the
rotation path inactive in both.

## Changed Path

Only native FULL frames at 180 degrees use the new candidate. It captures two
512-byte PSRAM blocks into one fixed, 128-byte-aligned, 1024-byte internal SRAM
workspace, reverses their RGB565 pixel pairs with 32-bit operations, and writes
the blocks back contiguously. Both source blocks are read before either is
overwritten. A bounded scalar tail handles other lengths.

There are no per-frame heap allocations, full-frame scratch buffers, worker
tasks or new DMA/PPA jobs. The GUI owns this workspace and holds the frame until
rotation finishes, before the existing framebuffer handoff. The original scalar
routine remains the reference. PARTIAL and native 0-degree paths are unchanged.

Panel timings, render profile, buffers, normal completion synchronization,
orientation persistence, touch mapping and the omitted forced boot-resync are
retained. In particular, 180 degrees still uses FULL; DIRECT-at-180 is not part
of this narrow optimization.

## A/B Comparison

Build and flash the normal P4 display sketch yourself.

1. Select render mode 4 if necessary, then choose 180 degrees in System.
2. Run `rotcopy` or `rotcopy status`. Version 1.0.43RC defaulted to
   `SRAM-blocked`; version 1.0.44RC defaults to `reference`.
   It should report `active=yes` at native 180 degrees.
3. Run the same scroll benchmark as before and retain the output.
4. Run `rotcopy reference` and repeat the same benchmark with the original
   scalar rotation. Neither this command nor `rotcopy fast` changes the angle,
   renderer, PPA policy, NVS settings or display timers.
5. Return with `rotcopy fast`. If it is slower on the hardware, use
   `rotcopy reference` until the next revision.
6. Recheck 0 degrees, image edges, scroll quality and 0-to-180-to-0 changes.
   Do not issue `rgbresync`.

The choice is RAM-only; reboot restores the build default. Changes are rejected
during benchmarks or updates. Queries and changes use the existing GUI diagnostic
lock. Saved benchmark details capture the actual angle and backend used by that
measurement, so later angle/backend changes do not relabel an old result.

Look for `P4 BENCH ROTATE: orientation=180 deg LVGL=FULL path=SRAM-blocked`,
FPS, `pre-submit incl. rotation`, handler-minus-flush, submitted/confirmed
counts, MCU gap and PPA errors. Compare both paths in this same build.

## Verification Scope

928 host cases compare the production blocked helper with the extracted actual
old routine and an independent reverse/XOR reference. These include misaligned
16-bit pointers, odd lengths, block boundaries, whole 800x480 frames, guard
regions and two reversals restoring the original. Source contracts check GUI
ownership, benchmark/update guards, captured result labels and 0-degree/PARTIAL
isolation. Host checks do not model PSRAM cache behavior, physical FPS or WiFi
responsiveness; hardware validation remains required.
