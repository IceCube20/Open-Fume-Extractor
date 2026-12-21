> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Home module-card order

Prepared versions: QSPI 320x480 1.4.55RC, ST7796 320x480 1.0.65RC,
S3 RGB 800x480 1.4.84RC and P4 RGB 800x480 1.0.41RC.

The existing JBC summary stays first when it is present. The addressed operational
card matching the MCU's selected main output (`status.output_addr`) follows it.
All remaining supported operational cards keep their existing category/type/address
order. The choice of main input does not affect this order.

Selecting another main output reorders the existing widgets; nothing is removed
or duplicated. Offline status does not move the selected module down. With no
selected output, or when it is absent from the module cache, the original order
remains. JBC grouping, the set of supported cards, and all click destinations
remain unchanged. A change of main output resets the independent right-hand card
list on wide displays to the top, once, so the selected output is visible below
JBC. Normal telemetry refreshes do not override the user's scroll position.

Host tests exercise the production comparator for each display, including every
supported category, several same-type addresses, no selection and missing selected
modules. Target checks should include changing the main output while on Home,
opening the reordered cards, and retaining the order after switching screens.
