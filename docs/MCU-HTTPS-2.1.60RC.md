> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Optional MCU HTTPS and MQTT TLS (2.1.60RC)

Local development candidate. Compilation and host tests are not hardware approval.
No device is flashed automatically and HTTPS remains disabled by default.

## Build Selection

Set `OFE_WEB_HTTPS_ENABLE=1` in the board's private build configuration, before
`WebTlsConfig.h` is included, or pass this Arduino CLI property:

```text
--build-property compiler.cpp.extra_flags=-DOFE_WEB_HTTPS_ENABLE=1
```

The default value is `0`: ordinary HTTP on port 80, with the HTTPS server code
compiled out. Value `1` uses HTTPS on port 443, with no public HTTP listener or
automatic plaintext fallback. The existing WebServer listens only on loopback
port 18080 in this mode. Never forward that backend port to another interface.
The optional server uses ESP-TLS and the SDK's mbedTLS implementation.

The tested compiler baseline is Arduino-ESP32 3.3.12 / ESP-IDF 5.5.5. The server
requires SDK TLS-server and network-loopback support. Keep HTTP and HTTPS images
clearly named and separate. Switching from HTTP to HTTPS requires opening the
new `https://<MCU-IP>/` address after the OTA restart.

The S3 has 16 MiB flash and 8 MiB PSRAM, but its current OTA application slots
are only `0x330000` bytes each. Check the actual image against both slots, not
Arduino's reported total flash capacity. No partition migration is included.

## First Connection and Trust

1. Open `https://<private-MCU-IP>/`. A browser warning is expected initially.
2. Compare the SHA-256 certificate fingerprint with the MCU's serial `webcert`
   output before accepting a site-specific certificate exception. The serial
   startup log also prints the fingerprint. Do not trust an unknown certificate
   merely because the page claims to be your MCU.
3. Network/System shows HTTPS status, the fingerprint and an authenticated
   certificate-download link. The downloaded PEM contains the public certificate,
   never the private key.

Private IP addresses do not receive ordinary publicly trusted Web PKI
certificates. Trust is therefore a one-time local decision for this certificate
and client/browser profile, not automatic Google-style public trust. Browser
exception handling varies; some managed browsers may not allow an exception.
Do not install the device's leaf certificate as a broadly trusted root CA.

The MCU generates its own P-256 key and SHA-256 self-signed leaf certificate.
It includes server-auth usage and SAN entries for the initial active IPv4
address, setup-AP address, configured static addresses and local hostname.
The identity is persisted in NVS and checked against the device UID and key
pair. Ordinary OTA and restarts retain it. It expires after approximately five
years. An offline first boot uses the build date if NTP is not available.

A changed IP/hostname, expired certificate, erased NVS or replacement MCU may
require renewal and fresh trust. `webcert reset confirm` deletes only this HTTPS
identity and restarts; it is blocked during firmware updates. Obtain and verify
the new fingerprint afterwards. Certificates are not silently regenerated when
stored identity data is corrupt. The private key is not in ordinary configuration
backups; NVS is not made encrypted by this feature.

In HTTPS builds the setup AP must be opened manually at
`https://192.168.4.1/`. Plain HTTP captive-portal probes will not open the page.
There is deliberately no HSTS setting or automatic downgrade to HTTP.

## Home Assistant

The local native-integration candidate 0.1.32rc1 accepts a SHA-256 certificate
fingerprint during setup/reconfiguration. Enter an `https://` URL and the
verified 64-hex-digit fingerprint (colon-separated format is also accepted).
A wrong pin is rejected before HTTP credentials or commands are sent. Without
an explicit pin, ordinary HTTPS CA validation remains enabled; verification is
never globally disabled. HTTP remains supported for HTTP MCU builds.

Changing protocol or certificate requires reconfiguring the integration and,
after certificate renewal, updating the pin. Existing device identity remains
the MCU UID. HTTPS services advertise `_https._tcp` instead of `_http._tcp`.

## MQTT TLS

The MQTT TLS checkbox continues to select encryption. With TLS disabled, MQTT
uses its plain transport. With TLS enabled, a valid broker CA certificate is
required and the SDK verifies the broker. No `setInsecure()` fallback remains.
CA PEM input is capped at 16 KiB and copied to MQTT-task-owned storage before
the secure client borrows it. Editing the web form cannot invalidate that
borrowed certificate pointer.

Previously saved TLS configurations without a CA will now fail closed. Add the
correct broker CA, or explicitly disable TLS only when plaintext is intended.
Do not remove TLS merely to conceal certificate, hostname or clock errors.
The existing PubSubClient socket timeout remains unchanged; this change does
not add a new MQTT transport or promise faster broker connection establishment.

The CA field now has 16 rows, a 320-pixel initial height and vertical resizing.
Save and display-pairing actions have additional spacing. Checkbox dimensions
are unchanged; the actual TLS checkbox measured 13 by 13 pixels in the browser
fixtures at desktop and mobile widths in both themes.

## Resource Bounds and Validation

The HTTPS worker has a 12 KiB stack, two concurrent sessions on P4 and one on
S3, reusable 2 KiB buffers per direction and a 64 KiB internal-free-memory guard
before allocating a TLS session. SDK TLS contexts still allocate per connection.
Limits are four accepts per second, four seconds for handshaking, two seconds
for backend connection and fifteen seconds without progress. Progressing uploads
have no extra absolute transfer limit. Slow-client exposure is bounded, not
eliminated, and existing HTTP request/body limits still apply.

HTTPS adds cryptography, a worker and a loopback copy. Do not claim zero runtime
cost: measure bus timing, LED animation, MQTT, stack watermarks, heap/largest
block and OTA under realistic concurrent load before enabling it by default.
Encryption is not a replacement for authentication, firmware signatures, secure
boot, flash encryption or physical RS485 access control.

Local checks:

- Native tests use actual MCU certificate-generation/storage code with mbedTLS
  3.6.6 and test key pairing, SANs, persistence and failure paths.
- Native relay tests cover partial writes, retry buffer stability, backpressure,
  oversized reads, disconnection and timer wraparound.
- MQTT setup tests reject missing CA and retain stable owned certificate data.
- Real aiohttp/OpenSSL HTTPS tests exercise the production-generated certificate,
  pinned authentication/CSRF, incorrect pins and IP/hostname SAN validation.
- Browser layout checks cover 320, 390 and 1366 pixels in light/dark mode.
- `tools/tests/check_web_transport_image.py` verifies chip/revision, HTTP/HTTPS
  marker, source snapshots, version and both actual OTA-slot capacities.

Final local image checks for 2.1.60RC-Developer:

| Board | Web transport | Raw image bytes | OTA slot bytes | Free slot bytes |
|---|---|---:|---:|---:|
| MCU-S3 | HTTP | 3269792 | 3342336 | 72544 |
| MCU-S3 | HTTPS | 3309536 | 3342336 | 32800 |
| MCU-P4-PoE V3 | HTTP | 3966832 | 5242880 | 1276048 |
| MCU-P4-PoE V3 | HTTPS | 4007360 | 5242880 | 1235520 |
| MCU-P4 PRE-V3 | HTTPS | 4005024 | 5242880 | 1237856 |

The S3 HTTPS image fits, but its roughly 32 KiB reserve is small. These are
application-image sizes, not runtime heap measurements. HTTP/HTTPS mode, source
snapshots and OTA capacity were checked before local signing. The local HA
suite passed 197 tests; MCU Python checks passed 452 tests with one skip.
Native TLS, relay, MQTT, bus/request, runtime and network tests also passed.
Nothing was flashed or published by these checks.

Successful host tests and builds do not prove ESP socket behavior, physical
browser trust flow or unchanged hardware performance. Those remain device tests.
