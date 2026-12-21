> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# HTTPS Transfer Repair Candidate (2.1.65RC)

Local candidate only. No device installation or GitHub publication is implied.
Firmware OTA and physical USB-stick acceptance on the actual board remain required.

## Build Switch

`src/WebTlsConfig.h` retains `OFE_WEB_HTTPS_ENABLE=0` by default:

- `0`: original public HTTP server on port 80; no TLS allocator or browser gate.
- `1`: HTTPS on port 443; the existing application server is loopback-only.

Arduino CLI can select either with
`--build-property compiler.cpp.extra_flags=-DOFE_WEB_HTTPS_ENABLE=0` or `=1`.
Do not confuse the HTTP and HTTPS test artifacts. MQTT's independent TLS option
and CA verification remain unchanged. Switching builds does not erase the saved
HTTPS certificate, but HA's configured URL must match the chosen protocol.

## Why the Earlier Tests Were Insufficient

The two-slot server and serialized JSON-poll test did not cover a foreground
firmware XHR or USB file request alongside browser polls and a separate HA client.
Those transfers were intentionally excluded from background polling coordination,
so a third connection could still cause LRU eviction. The user reported timeouts
and Fetch network failures. This is a supported failure mechanism, not proof that
every reported device error had the same cause.

The backend proxy also had a three-second socket timeout. Existing update routes
can wait longer, including a 15-second module-queue wait. A short proxy timeout
can break otherwise permitted backend work. Increasing it does not replace the
route's own deadlines, transfer ownership or firmware verification.

## Changes

- P4 HTTPS has four TLS slots and two concurrent browser background-poll lanes.
  Same-origin Web Locks coordinate the two lanes across compatible tabs. These
  are bounded concurrency settings, not unlimited parallel application handlers.
- Install the public mbedTLS allocator callback before network/TLS workers start.
  Allocations of at least 4096 bytes use PSRAM; smaller allocations use internal
  RAM. Overflow/zero sizes are rejected. Large allocations do not fall back into
  the internal task/control reserve when external allocation fails.
- The allocator is process-wide, including outbound MQTT/C6 HTTPS clients, not
  only the HTTPS listener. Existing allocations remain free-compatible with
  ESP-IDF heap-capability freeing. This does not assert that all cryptographic
  secrets stay in internal RAM or add PSRAM-at-rest encryption.
- The stock Arduino/IDF SDK is unchanged. This uses
  `mbedtls_platform_set_calloc_free`, not incompatible sdkconfig header defines.
  The [Espressif mbedTLS configuration](https://github.com/espressif/esp-idf/blob/v5.5.5/components/mbedtls/port/include/mbedtls/esp_config.h)
  enables the platform allocation interface; its default allocator otherwise
  follows the [internal-only memory choice](https://github.com/espressif/esp-idf/blob/v5.5.5/components/mbedtls/port/esp_mem.c).
- Failed early P4 memory setup stops HTTPS with a serial diagnostic; it does
  not silently expose public HTTP. S3 keeps its existing allocator/client limit.
- Update, USB and configuration-import proxy operations use a 30-second socket
  timeout; ordinary state/API reads retain three seconds. Frontend socket
  send/receive waits are ten seconds. Progressing bodies are streamed, not loaded
  into a whole-file MCU buffer.
- Report failed request method, path without query credentials/tokens, and proxy
  stage to serial. Do not log Authorization, Cookie or request bodies.

Certificate identity, authentication, CSRF/Origin checks, chip/revision checks,
Ed25519 validation, upload ownership and no-ambiguous-command-retry behavior
are unchanged.

## Local Evidence

- Actual production allocator with real Mbed TLS 3.6.6: P-256 key generation and
  key-pair checks, client/server SSL setup, four simultaneous SSL contexts,
  allocation/free lifecycle, overflow, missing PSRAM and allocation failure.
  Capability flags are host test doubles, not measured P4 memory placement.
- Production proxy with SDK doubles: binary multipart and 7 MiB streaming,
  required-CA/credentials/CSRF isolation, transfer versus normal timeout selection,
  malformed/truncated messages and recovery. Doubles do not prove actual SDK
  packet timing or Arduino multipart-parser behavior.
- Edge with real local TLS: the actual firmware `postBlob` XHR/FormData function,
  USB-style multipart chunks, and a 7 MiB binary download with SHA-256 verification.
  Two browser polling lanes and an independent serialized HA-like client remain
  active. The recorded four-slot fixture had four connections, no evictions,
  no poll/HA errors, one upload and four USB writes.
- MCU regressions and HA HTTPS/pinning tests are run separately.

The local transport fixture is not a real firmware flash, Ed25519 acceptance
test through the device, physical FAT write/read, P4 heap test or CPU benchmark.

## Required Hardware Acceptance

After separately approved installation: hard-reload the browser and test one
signed MCU OTA, a module update, C6 file selection, USB write/read/import with
matching hashes, cancellation and simultaneous HA/browser traffic. Observe
internal heap minima, TLS connection deltas, errors and bus timing. Do not call
this fixed or stable solely because host tests or compilation pass.
