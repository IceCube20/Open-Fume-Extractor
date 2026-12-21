> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Persistent HTTPS (2.1.61RC)

**WITHDRAWN TEST BUILD: do not flash either P4 HTTPS-SDK test image.**
After installing the P4-PoE image, the user reported loss of browser and HA
access. The serial log confirmed `Failed to init session ticket support` with
`ESP_ERR_NOT_SUPPORTED`. The application incorrectly checked only the mbedTLS
ticket flag, not the additional ESP-TLS ticket flag required by the SDK API.
The HTTPS listener therefore never started. See the [2.1.62 correction](MCU-HTTPS-2.1.62RC.md).
Successful host tests and image/signature checks did not validate that hardware
startup path. The PRE-V3 variant is also held
because it shares that path, not because a PRE-V3 hardware failure was observed.
No factory reset, certificate reset or full flash erase is recommended.

Local test candidate, not a hardware-approved release. HTTPS is still optional
through `OFE_WEB_HTTPS_ENABLE=1`; normal HTTP builds do not include this server.

## Why Change the First HTTPS Version?

The first TLS relay retained the Arduino WebServer's `Connection: close` response.
Repeated browser and HA polling therefore needed new external TLS connections.
The reported P4-PoE snapshot showed 54% aggregate CPU, Core 0 at 65%, Core 1 at
44%, and 1.2 status requests/s. That snapshot is not a matched HTTP/HTTPS
benchmark and does not establish a precise TLS CPU cost.

[Espressif's HTTPS-server documentation](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32p4/api-reference/protocols/esp_https_server.html#performance)
distinguishes initial session setup from faster requests over an existing secure
socket. Version 2.1.61 follows that model instead of slowing the polling interval.

## New Data Path

- Espressif `esp_https_server` owns the external HTTPS listener and HTTP/1.1
  persistent connections. SDK server session tickets are enabled when compiled
  into the SDK. The previous application-level one-millisecond poll loop is gone.
- `esp_http_client` streams each request to `127.0.0.1:18080`. The existing MCU
  WebServer remains loopback-only and retains authentication, same-origin/CSRF,
  route dispatch, file operations and firmware signature/chip checks.
- Only the cheap internal HTTP connection closes after each request. Backend
  transport headers are not copied to the external connection. SDK parsers handle
  Content-Length and chunked responses; the HTTPS response is streamed using
  the SDK response API, without buffering a whole firmware or USB file.
- Original Host, Authorization, Origin, Referer, CSRF, multipart Content-Type,
  cache and range request headers are forwarded. Reused backend-client headers
  are cleared before each request, including omitted credentials and CSRF tokens.
- TCP_NODELAY is enabled through public SDK socket APIs on the external TLS
  connection and internal HTTP client; the Arduino backend server already enables
  it. Small control replies should not wait for an extra Nagle coalescing cycle.
- Status codes, authentication challenges, redirects, content disposition,
  content encoding, ETag and security headers are preserved. Redirect following
  and automatic authentication retries are disabled in the internal client.

There is no public HTTP fallback and no certificate-verification bypass in HA.
This is not a general-purpose forward proxy: the destination is fixed to MCU
loopback, unsupported methods/framing are rejected, and all application routes
still enforce their original security checks.

## Trust and Compatibility

The NVS identity format, key, certificate and fingerprint are unchanged from
2.1.60. Ordinary OTA should not require a new browser exception or HA pin.
Do not use `webcert reset confirm` simply to install this update: it intentionally
replaces the identity and requires new trust.

HA 0.1.32rc1 already supports this firmware's HTTPS API. The HA problem with the
older installed integration was resolved by installing the HTTPS-capable local
package and configuring the SHA-256 pin. No additional HA release is required
for persistent MCU connections.

## Limits

- SDK worker: Core 0, priority 1, 12 KiB stack; maximum two TLS sockets on P4,
  one on S3, with SDK LRU socket cleanup. One S3 socket can be a limitation when
  browser and HA access the device simultaneously.
- Handshake timeout: four seconds. Stream receive/send timeouts: three seconds
  without progress. TCP keepalive probes use 15-second idle, five-second interval
  and three attempts. These TCP probes are not the HTTP persistence mechanism.
- SDK-managed connection setup replaces the old per-accept memory/rate checks.
  Startup checks for 64 KiB free internal memory; this is not a per-connection
  heap guarantee. SDK TLS contexts still consume internal heap per connection.
- Reusable proxy workspace prefers PSRAM: 2 KiB stream buffer, 2 KiB request
  header scratch, 8 KiB response header pool and bounded metadata/URL storage.
  The reused SDK backend client has a 2 KiB receive and 8 KiB transmit buffer;
  its transmit buffer covers the allowed URI plus request headers. SDK buffers
  and header management still allocate; this is not allocation-free.
- Maximum URI: 2048 bytes; SDK request-header budget: 4096 bytes; individual
  forwarded request-header values must fit a 2048-byte scratch buffer. Response
  metadata is limited to 16 forwarded headers in the shared 8 KiB pool.
- Multipart bodies are streamed. The SDK client's signed `int` write-length API
  limits a single incoming request to `INT_MAX` bytes; unsupported larger bodies
  receive HTTP 413 rather than being truncated. This does not restore the old
  6 MiB limit.
- Backend failures and incomplete data close the frontend connection. Commands
  are not automatically resent. No WebSocket or chunked-request upload support
  is added; the existing application uses ordinary HTTP multipart requests.

S3 still has only `0x330000` bytes per OTA application slot despite 16 MiB flash.
The new HTTPS build must pass the exact slot-size check before distribution.
Do not infer OTA compatibility from Arduino's reported total flash capacity.

## Device Comparison

In developer mode, MCU Runtime now includes **HTTPS (Core 0)** and cumulative
HTTPS request, established-TLS-connection and error counters. The same counters
are under `runtime_profile.https` in `/state`. Byte counters are 32-bit cumulative
values and wrap after 4 GiB.

1. Use the same MCU, modules, MQTT setup, browser tabs and HA polling interval as
   before. Allow startup/discovery to settle.
2. Observe a continuous 30-60-second window. Requests should increase regularly;
   the established-connection counter should stay mostly stable for clients
   that reuse connections. Initial page assets and LRU cleanup can add connections.
3. Compare aggregate/core CPU and the separate HTTPS task CPU. Task percentages
   use 100% per core, whereas aggregate MCU CPU is averaged over both cores.
4. Check current/minimum internal heap, largest free block, scheduler/loop maxima,
   MQTT failures and bus misses. Test HA controls, CSRF rejection, module/MCU OTA,
   USB upload/download, browser reload and interrupted transfers.
5. Close HTTPS browser tabs and observe CPU through MQTT for an idle comparison.
   Keep HA enabled/disabled consistently between measurements.

No particular CPU reduction is promised before this device test. Compilation,
host-side SDK doubles and native crypto tests cannot verify real ESP session
reuse, stack watermarks, concurrent-client behavior or unchanged bus timing.

## Local Tests

- Actual proxy implementation with SDK doubles: 100 sequential requests, omitted
  credential/CSRF isolation, all supported methods, 401/redirect/security/cache
  headers, 7 MiB binary multipart streaming with short reads/writes, malformed
  framing, metadata limits, incomplete responses, send failures and recovery.
- Existing mbedTLS 3.6.6 tests still execute production certificate generation
  and persistence code. HA's real aiohttp/OpenSSL pin/SAN tests remain applicable.
  The pinned HA client test also verifies that authenticated session/control
  requests reuse one real local TLS connection when the server keeps it open.
- Native task/phase profiler tests cover HTTP and HTTPS compilation, HTTPS Core 0
  load, counters and absence of HTTPS metadata in ordinary HTTP builds.
- Full MCU Python suite, firmware source/chip/HTTP-mode/OTA-capacity checks and
  separate real Arduino builds complement these targeted tests.

No device is flashed and no GitHub release is published by this preparation.

## Final Image Checks

| Variant | Image bytes | OTA slot bytes | Result |
|---|---:|---:|---|
| P4-PoE V3 HTTPS | 4068720 | 5242880 | Fits; local test only |
| P4 PRE-V3 HTTPS | 4066480 | 5242880 | Fits; local test only |
| P4-PoE V3 HTTP | 3963632 | 5242880 | Fits; local HTTP comparison |
| S3 HTTPS | 3365184 | 3342336 | BLOCKED: 22848 bytes too large |

Do not flash or distribute the S3 HTTPS build with the current partition table.
There is no signed S3 HTTPS 2.1.61 test image. Normal HTTP remains the intended
S3 configuration for this iteration. A larger S3 OTA layout requires a separately
planned migration; changing the total flash selection does not resize installed
OTA partitions. A failed image check invalidates the previous success report
before exiting, so an old build's report cannot approve this oversized image.
