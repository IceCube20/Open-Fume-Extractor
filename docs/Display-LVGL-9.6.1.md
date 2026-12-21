> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# RGB Displays: LVGL 9.6.1

S3 RGB 1.4.88RC and P4 RGB 1.0.48RC accept LVGL 9.6.0 and 9.6.1.
Other major, minor or patch releases remain blocked until reviewed. The P4
preparation template uses the same explicit allowlist as the production sketch.

An Arduino library update from 9.6.0 to 9.6.1 previously triggered the exact
version guard, even when the board and PSRAM settings were correct. The installed
library remains unchanged; no global library downgrade or configuration edit
is performed by this fix.

Review compared the official tags, including display/buffer handoff, the draw
evaluator ABI, PPA cache helpers and the static font interface. LVGL 9.6.1 adds
the descriptor field `glyph_bitmap_len`. The OFE A4-to-A8 font cache now sets
that field to the size of its converted pixel area for 9.6.1; the field access
is compiled out on 9.6.0. Existing C-array fonts remain valid with length zero.

The host font test checks original and cached pixels, metrics, kerning and
fallbacks with actual LVGL sources, including a bounded A4 source converted
to A8. Source tests reject unreviewed LVGL versions. These checks do not replace
hardware regression after a library update: verify cold boot, scrolling,
0/180-degree switching and WiFi/RS485 OTA. Render modes, orientation defaults,
timings and CPU/PSRAM clocks are unchanged.

Upstream references:

- [LVGL 9.6.1 release](https://github.com/lvgl/lvgl/releases/tag/v9.6.1)
- [Changes from 9.6.0 to 9.6.1](https://github.com/lvgl/lvgl/compare/v9.6.0...v9.6.1)
