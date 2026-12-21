> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Display WiFi reception indicator

Prepared versions: QSPI 320x480 1.4.56RC, ST7796 320x480 1.0.66RC,
S3 RGB 800x480 1.4.85RC and P4 RGB 800x480 1.0.45RC.

The original LVGL WiFi symbol remains unchanged. At reduced reception levels,
a matching full-size gray symbol behind the active glyph keeps unused arcs
visible. Dark mode uses #667888 and light mode uses #7A8794. Active components
retain the existing MCU connection status color.

Both labels share the same 24x20 slot, font and glyph centering. The background
cannot intercept touches and is hidden for wired mode and full reception.
It is created once with each header, tracked and cleared with its other widgets;
normal signal updates do not allocate new widgets or add WiFi queries.

Hardware checks: compare weak, medium and strong reception in both themes;
switch between wireless and wired mode; open connection settings by tapping
the symbol; change display orientation and rebuild screens by changing theme.
Rendering profiles, rotation, DMA synchronization and RSSI thresholds are unchanged.
