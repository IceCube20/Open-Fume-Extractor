> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# USB / SD Transfers - 2.1.67RC

## Changes

Both P4 profiles keep HTTP as their default. The shared USB-stick and SD-card
upload path advertises `upload_chunk_limit=65536` separately from the unchanged
8192-byte worker/read block size. Clients without that capability use the legacy
8 KiB request size. File and firmware validation limits are not increased.

The Arduino 3.3.12 WebServer multipart parser delivers at most 1436 bytes per
callback. Previously each fragment synchronously handed work to the storage
task, and each 8 KiB browser block required its own HTTP request. A fixed 8 KiB
PSRAM scratch buffer now aggregates these fragments. The scratch allocation is
made once, lazily, not per fragment/request; no whole-file buffer is introduced.

For a full 64 KiB request, the native callback/worker test verifies eight writes
instead of approximately 46 fragment handoffs. With negotiated 64 KiB requests,
a 1 MiB upload requires 16 requests rather than 128. These are structural counts,
not a claim about physical USB/SD throughput. The previous owner observation was
approximately 500 KiB/s; the new rate must be measured on the actual board/media.
Neither SD clock nor USB PHY configuration changes in this version.

One file part per request is permitted. Empty/malformed/oversized chunks, aborts,
allocation failure and media I/O errors are rejected. Only a complete multipart
END can acknowledge a chunk. The existing token, offset, replay-byte comparison,
temporary-file, final sync/rename, no-overwrite and safe-eject checks remain.
Partial failures never automatically restart or repeat writes.

If the browser disconnects in the middle of a multipart request, the callback
releases only the upload token bound to that request. The storage worker closes
and discards its temporary file. If the page is reloaded between completed
requests, there is no abort event: the status exposes an explicit cancellation
action for an unfinished upload. Confirm cancellation, wait for worker cleanup,
then switch drives. A currently committing file or active download is not
cancelled by this control. Another upload is never silently cancelled on load.

## Drive Selection

The old generic 409 response did not identify the reason for a rejected switch.
Selection now returns a stable code: `BUSY`, `STALE`, `DISCONNECTED`, `CHANGED`,
`INVALID_SELECTION` or `UPDATE_BUSY`. This distinguishes transient state changes
from a missing/replaced device or a firmware-update lock. It does not prove which
condition caused the owner's original report.

The browser may retry only a selection explicitly rejected with HTTP 409 and a
retryable code, within a small bounded attempt budget, after refreshing status.
Source and target drive identities must stay unchanged. A changed card/stick,
active transfer, update lock, network timeout or server error is not an invitation
to retry writes, cancel another transfer or silently choose a replacement medium.

## MCU Firmware-Update Cleanup

This is separate from a USB/SD file upload. Interrupted MCU OTA sessions release
their Update object, signature state, progress and display/update lock. A session
without successful data activity for 30 seconds is abandoned by the same serialized
WebServer caller that owns all Update API calls. The cleanup is not run concurrently
with a flash write from a second control task.

For the chunked MCU API, multipart file END alone does not acknowledge a complete
chunk request: the normal request handler must accept its trailing framing. A
missing handler completion cleans up the uncommitted session. The separate
`/update/master/end` request validates and commits the complete firmware image.

The public legacy `/update/master` endpoint remains disabled with HTTP 410. Its
retained one-shot handler, exercised by native regression tests, intentionally
commits at file END after validating the complete firmware payload. Successful
`Update.end(true)` immediately latches the commit and schedules a restart in
3 seconds, even if trailing multipart framing is malformed or the client then
disconnects. That request may fail, but the image has already been committed.
For both paths, late abort callbacks, idle cleanup or a lost acknowledgement
must not undo the committed image or cancel its scheduled restart.
Signing, payload/chip/revision checks remain required. A rejected attempt to start
another upload must not cancel or poison the current session.

## Validation

Native tests execute the actual batch implementation and extracted production
HTTP callbacks with the real storage worker code against controlled VFS/SDK
fakes. They check both USB and SD byte identity, 64 KiB and legacy requests,
1436-byte fragmentation, eight-write aggregation, abort, excess body length,
duplicate file parts, I/O failure, request bounds and detailed selection errors.
Browser tests cover capability negotiation and safe selection-retry behavior.

Local validation on 2026-11-27:

- Python regression suite: 458 tests, no failures, one skipped.
- Seven browser storage suites passed, including reload cancellation and the
  320-pixel mobile layout. An 8 MiB upload was byte-identical with both negotiated
  64 KiB requests and the legacy 8 KiB fallback.
- Native USB/SD transfer suites and the actual Arduino 3.3.12 / IDF 5.5.5 SDK
  syntax checks passed. OTA recovery passed 175 native scenarios per S3/P4 target.
- Both P4 HTTP images compiled, matched the canonical source snapshots and
  passed chip/revision, flash-size and dual-OTA-slot checks. Signed test packages
  were verified with the public Ed25519 key. Neither image was flashed or published.

| HTTP test image | Image bytes | Unsigned image SHA-256 |
| --- | ---: | --- |
| P4 PoE V3 | 3983056 | `33b8f94839b6d964da73d6c32f834a548682564aa88ec37b59468531a600ffa1` |
| P4 PRE-V3 | 3980624 | `722530e09fbec3a30475ced4796f06ec4f12ae024df0980959edee10532c10a7` |

The signed packages are in `Master und Modul Firmwares Signiert Develope`, named
`MCU-P4-POE-2.1.67RC-Developer-HTTP-USB-SD-TEST.bin` and
`MCU-P4-2.1.67RC-Developer-HTTP-USB-SD-TEST.bin`. Reload the browser without cache
after installing to enable the updated transfer controls and chunk negotiation.

Physical speed, long-duration transfer reliability, full-media behavior and
power-loss durability require owner testing. Start with backed-up media and a
large ordinary file, download it again and compare bytes/hash before using the
medium for firmware updates or the only copy of important data.
