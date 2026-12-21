> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# USB / SD Transfer Rate - 2.1.68RC

This measurement build adds upload-rate reporting to the shared USB/SD browser,
including uploads from the computer, OFE exports and save dialogs.
The 2.1.67 storage blocks, HTTP upload negotiation, DMA behavior, SD clock and
worker priorities remain unchanged so that measurements have a comparable baseline.
HTTP remains the default; MQTT TLS is independent.

Rate reporting must use completed transfer bytes and elapsed monotonic time, not
the nominal network link rate. Saving a file includes a separate final commit;
bytes acknowledged during upload do not mean the destination file is committed.
The existing explicit cancellation, no-overwrite, temporary-file, drive-instance
and final-sync protections remain in force.

The live display uses KiB/s or MiB/s, with transferred bytes and an approximate
remaining time. A 500 ms display timer and two-second exponential smoothing keep
the rate readable; after five seconds without an acknowledgement it shows zero
without an ETA. Until the first acknowledgement it shows a waiting state. Final
commit has a separate indeterminate state with no stale rate/ETA. Only a successful
commit and completed worker state produce the saved message and an average rate,
including begin and commit time. Failure never reports a success average.

Normal browser-managed downloads remain streaming downloads. They must not be
converted into whole-file JavaScript buffers merely to display a rate.

Browser regression coverage includes delayed/failed acknowledgements, stall
decay, final-commit waiting, both media and German/English layouts at 320 and
1440 pixels. The existing streaming tests still verify byte-identical 8 MiB
uploads and that normal browser downloads do not construct whole-file objects.

For a useful hardware comparison, use the same ordinary large file, board,
network connection and medium. Record USB and SD separately, with no concurrent
firmware update. Download the result and compare its bytes or SHA-256 with the
original. Do not use the only copy of important data for performance tests.

## Local Validation

On 2026-11-27, all eight USB/SD browser suites passed, including the new rate
suite and the seven existing storage/picker/drive/file-manager/streaming/SD/cancel
suites. Mobile and desktop screenshots were checked. Both P4 HTTP images compiled
and passed canonical-source, flash size, chip/revision and OTA-slot verification.
Both signed packages passed SHA-256 and Ed25519 verification. No device was flashed
and no GitHub publication was made; actual hardware rates remain to be measured.

| HTTP image | Image bytes | Unsigned image SHA-256 |
| --- | ---: | --- |
| P4 PoE V3 | 3985488 | `dd059d054e7cca026cc509a810a9f533ff0b119355b68423ebde3cab248dff93` |
| P4 PRE-V3 | 3983056 | `7c167016c7c1602ce9fe8771d8224c891b2cfae316909f53428bcb7570829cf1` |

Signed test packages are in `Master und Modul Firmwares Signiert Develope`:
`MCU-P4-POE-2.1.68RC-Developer-HTTP-USB-SD-RATE-TEST.bin` and
`MCU-P4-2.1.68RC-Developer-HTTP-USB-SD-RATE-TEST.bin`. Reload the browser without
cache after installation so that the new display is loaded.
