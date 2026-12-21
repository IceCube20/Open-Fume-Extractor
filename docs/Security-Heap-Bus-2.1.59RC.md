> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Security, Heap and Bus Hardening - MCU 2.1.59RC

Date: 2026-11-26. Local engineering review, not a penetration-test certificate.

## Scope

Reviewed the shared S3 MCU source and generated PRE-V3/P4-PoE variants:
HTTP authentication/CSRF and upload registration, JSON buffers and state/
descriptor serialization, RS485 framing and receive budgets, authenticated
display UDP sessions, and streaming firmware verification. This is not a full
review of every local-device protocol, module firmware or external library.
No live device, broker, router, certificate store or eFuse was changed.

## Changes

- Fixed a stack out-of-bounds read in `OfePsramTextBuffer::appendFloat`:
  `snprintf` returns the required length even when its output is truncated.
  Oversized/non-finite values now mark the buffer failed without appending
  stack contents. Normal two-decimal formatting remains unchanged. Callers
  must check `ok()` before publishing, as the state/descriptor handlers do.
- Checked size arithmetic before flash-string concatenation, geometric growth
  and capacity rounding, including space for the terminating byte. Allocation
  failure preserves the old allocation and reports failure.
- Fixed an empty flash-string append on an unallocated buffer: it is now a
  no-op, rather than writing a terminator through a null buffer pointer.
- Restricted automatic CSRF injection to same-origin fetch, XHR and POST-like
  forms. External destinations and GET forms no longer receive the token.
  `fetch(Request)` now respects the Request method and headers; caller options
  are not mutated. Existing authenticated native clients remain supported.
- Made the server-side Origin/Referer comparison allocation-free and fail
  closed when a nonempty Origin/Referer is supplied without Host. Exact host/
  port boundaries are required; a hostname prefix is not sufficient. This
  check supplements, and does not replace, authentication and CSRF validation.
- Reused an explicitly PSRAM-backed descriptor response buffer instead of
  allocating/freeing a large Arduino String and escaped intermediate Strings
  on each request. Only external capacity is retained. The no-PSRAM fallback
  remains temporary. Failed responses return 503, never partial JSON. Exact
  length sending avoids an additional full-body String copy.

No task priorities, polling intervals, UART baud rates, bus wire format or
scheduler locking policy were changed. The descriptor buffer starts at 32 KiB
of PSRAM, is allocated lazily and may grow for larger inventories. This trades
retained external capacity for less allocation churn, not for additional
permanent internal RAM. Growth and fallback can still allocate.

## Bus Observations

The examined physical RS485 parser uses fixed storage, validates version,
length and CRC before accepting a frame, rejects joined malformed contents,
and limits each poll to 256 serial bytes. Its transport buffers need no heap
allocation. No functional parser refactor was justified by the tests.

Display LAN packets have HMAC authentication, session nonces/counters and
endpoint checks. HMAC is not encryption. The physical RS485 CRC is also not
authentication: an untrusted physical participant can inject bus traffic.
HTTPS on the web interface would not change either property.

Follow-up: physical `Stream::write` short writes are not currently exposed as
a separate bus TX diagnostic; the send counter is not a delivery guarantee.
Blind retransmission inside the link layer was deliberately not added.
Hardware timing, auto-DE/RE behavior and electrical faults require real tests.

## Tests and Performance Boundaries

- Python suite: 448 tests, one skipped.
- Native actual-buffer tests: 400,000 integer differential cases, 5,000 escaped
  byte strings, oversized doubles, infinity/NaN, near-SIZE_MAX arithmetic,
  allocation failure and recovery; existing steady-state path allocates zero
  intermediate Arduino Strings.
- Actual descriptor handler: exact escaped JSON and content length, live
  metadata changes, 100 warmed requests with zero buffer allocator calls,
  no-PSRAM fallback and allocation failure returning 503.
- Actual CSRF script: relative/absolute URLs, foreign origins, Request methods/
  headers, XHR reuse, forms and immutable caller options.
- Existing native runtime/mutex/MQTT tests and RS485 encoding/dispatcher tests;
  added 10,000 noise/recovery rounds and a noisy-port receive-budget assertion.

These host tests do not measure ESP32 CPU load or long-term fragmentation.
Before rollout, compare equal workloads on each board: idle, all modules,
HA at 0.5 s, MQTT, two web clients and OTA. After warm-up and after at least
one hour, compare per-core CPU, loop/scheduler maxima, response latency,
timeouts, internal free heap, largest free internal block and PSRAM usage.
A lower largest/free ratio alone is not proof of a leak; inspect trends and
allocation failures. No zero-performance-impact claim is made without this
hardware comparison.

P4-PoE local build: 3,965,568-byte app image, 71,188 bytes static RAM
(previous 2.1.58 build: 71,116 bytes), 32 MiB flash, chip ID 18, allowed
revisions 301..399. Merged image/export equality and Ed25519/SHA-256 package
verification passed. These checks do not constitute a physical-device test.

S3 local build: 3,268,848-byte app image, 88,396 bytes static RAM. Target
hardware has 16 MiB flash and 8 MiB PSRAM; the existing partition table gives
each OTA app slot only 3,342,336 bytes (0x330000), leaving 73,488 bytes for
this app. The compiler's reported 16 MiB maximum is not the actual OTA-slot
limit. Chip ID 9, firmware identity, exported-image equality, latest source
snapshot and signed-package verification passed. The partition layout was
not changed. PRE-V3 source was regenerated but no new PRE-V3 binary was built.

## HTTPS Decision

The current Arduino `WebServer` remains HTTP. HTTPS has not been enabled by
this refactor. HTTP Basic authentication does not encrypt credentials or
backups in transit. Do not expose the MCU directly to the internet.

Espressif's matching [ESP-IDF 5.5.5 P4 HTTPS server documentation](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32p4/api-reference/protocols/esp_https_server.html)
describes TLS support, significant initial session cost and approximately
40 KiB per SSL socket in the default configuration. Those are documentation
figures, not measurements of this firmware or guarantees for either board.
Our Arduino request/route/upload API is not the IDF HTTP-server API; changing
ports alone does not add TLS.

Two practical paths:

1. A TLS reverse proxy outside the MCU avoids MCU-side TLS work. It secures the
   browser-to-proxy connection only; proxy-to-MCU HTTP still needs a protected
   network and firewall policy. Preserve Host, validate forwarded origins and
   test HA/authentication/uploads. Do not use this as a claim of end-to-end TLS.
2. Optional native TLS, P4 first: introduce a separately tested server adapter,
   small connection limit, handshake deadlines/rate limits, persistent sessions,
   bounded request bodies and streaming OTA. Provision per-device certificates
   and private keys; never ship one shared private key. Test trust/SAN handling,
   renewal, recovery, HA URLs, S3 internal RAM and worst-case bus latency before
   making it a default. PSRAM does not eliminate all internal TLS requirements.

For the stated performance constraint, prefer an isolated-network proxy first;
native TLS remains a measured follow-up, not an untested default switch.

## Remaining Security Work

- The installed Arduino WebServer reads ordinary non-multipart request bodies
  before route authentication. Application auth is therefore not a complete
  defense against memory/time exhaustion from unsolicited clients. Body/header
  limits and pre-body authentication need a supported parser/server boundary;
  late handler checks alone cannot fix this. No SDK source was silently patched.
- MQTT TLS without a configured CA currently uses the explicit compatibility
  path `setInsecure()`: traffic is encrypted but the broker is not authenticated.
  Use a valid CA and correct broker name; removing compatibility should be a
  visible migration, not a silent connection-breaking change.
- Developer signature bypass, backup contents, physical access and debug/UART
  access remain trust boundaries. Keep signing private keys out of releases;
  signed OTA is not proof of secure boot or encrypted storage.
- Native TLS, rate limiting under hostile concurrent clients, all module
  parsers and full hardware soak/fault tests remain outside this completed pass.

## Reproduction

From the repository root:

```powershell
python -m unittest discover -s tools/tests -p 'test_*.py'
& ./tools/tests/master_runtime_native/run.ps1
& ./tools/tests/request_wait_native/run.ps1
node tools/tests/test_web_csrf.cjs
```

The native PowerShell runners currently use the documented local MSVC/SDK
paths. They compile production functions with controlled test doubles; they
do not connect to hardware.
