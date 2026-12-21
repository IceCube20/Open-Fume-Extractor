> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Passive RS485 length-error capture (MCU 2.1.73RC)

## Scope

The passive bus quality test now exports evidence for rejected OFE frames whose
decoded body length does not match the header. This is diagnostic capture, not
an error-recovery change or a fix for the underlying bus fault. Valid frames,
strict rejection, baud rate, timeouts and bus scheduling are unchanged.

Only the MCU must be rebuilt and installed to use this feature. S3, P4 PRE-V3
and P4 PoE share the implementation. Shared parser copies in module sources are
synchronized, but existing module firmware remains compatible and does not need
an update for this feature. No device is flashed by the tests.

## Capture And Export

- The MCU keeps the latest eight length errors in a fixed RAM ring. There is no
  per-error heap allocation, flash write or additional task.
- Each record owns up to 201 decoded bytes, including the header and CRC bytes.
  These are unescaped OFE body bytes, not an electrical trace or the original
  escaped wire stream. SOF and escaping bytes are not retained.
- Header fields, expected/actual lengths, observation uptime and whole-body,
  expected-prefix and optional second-segment CRC checks are exported.
- Every rejected header is explicitly marked `header_verified: false`. Its
  source address is not proof that the named module transmitted the bytes.
- The active browser quality-test session collects at most 64 records, retaining
  the newest ones. The same report is used for JSON download and USB export.
  Pre-test errors are excluded by the initial sequence cursor.
- `length_errors.observed`, `captured`, `missing`, `discarded`, `invalid_records`
  and `complete` make incomplete evidence visible. Bursts can overwrite the MCU
  ring between browser polls. Closing or suspending the page can also lose data.
- Capture records and existing parser counters are sampled separately. A rare
  snapshot-boundary discrepancy is reported conservatively rather than treated
  as proof of a healthy bus.

## API

The existing authenticated `/diagnostics/state` response includes small
`ofe_length_capture` metadata. It returns raw records only when the optional
`length_after` query is a decimal uint32 cursor. Invalid cursors return HTTP 400.
Sequence arithmetic handles uint32 wrap; stale/future cursors outside the valid
half range are explicitly rejected in the capture metadata.

The browser uses the existing diagnostics polling path while a passive test is
running. It validates and copies bounded records, handles duplicates and reports
gaps. Older MCU responses without capture metadata remain supported.

## Verification

The native test compiles the actual parser and capture/JSON code for all three
MCU source trees and feeds its JSON into the real browser session engine. It
covers invalid HTTP cursors, strict frame rejection, parser-buffer reuse, ring
overflow, concurrent reads/writes, sequence wrap, truncation and bounded exports.
The existing parser regression checks noise recovery, byte encoding, RX budget
and separation of physical RS485 from WLAN. Browser tests cover download and
responsive layouts in German and English.

An ESP target build and a new passive test on the physical bus are still needed.
After installing the MCU build, run a five-minute passive quality test and export
JSON so any new LEN errors can be examined with their captured bytes.
