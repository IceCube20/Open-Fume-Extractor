> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# HTTPS Startup Correction (2.1.62RC)

Local test candidate. Build and host tests do not establish hardware approval.
No device is flashed automatically; no GitHub publication is implied.

## Confirmed Failure in 2.1.61

The P4-PoE V3.2 serial log showed the MCU running normally on Ethernet at
192.168.10.12, but the SDK HTTPS listener failed before opening port 443:

```text
esp_https_server: Failed to init session ticket support. error: ESP_ERR_NOT_SUPPORTED
```

The application checked `CONFIG_MBEDTLS_SERVER_SSL_SESSION_TICKETS` alone.
The [ESP-TLS API in IDF 5.5.5](https://github.com/espressif/esp-idf/blob/v5.5.5/components/esp-tls/esp_tls.c)
also requires `CONFIG_ESP_TLS_SERVER_SESSION_TICKETS`. Without that second flag,
its initializer returns `ESP_ERR_NOT_SUPPORTED`; the
[HTTPS server](https://github.com/espressif/esp-idf/blob/v5.5.5/components/esp_https_server/src/https_server.c)
then aborts startup. This is not a C6, Ethernet or certificate-trust failure.

## Correction

- Enable SDK tickets only when both ESP-TLS and mbedTLS support are enabled.
- If a ticket-enabled start nevertheless returns `ESP_ERR_NOT_SUPPORTED` without
  a live server handle, retry once with tickets disabled. Keep the same encrypted
  transport, certificate, private key and HTTP/security configuration.
- Do not retry memory/configuration errors or replace HTTPS with public HTTP.
- Preserve HTTP/1.1 connection reuse and the existing bounded streaming proxy.
  HTTP keepalive does not depend on TLS session tickets.
- Log workspace/heap failures, SDK start errors, route-registration errors and
  the effective ticket setting instead of silently leaving no listener.

The shared source covers both P4 variants and the S3. HTTPS remains opt-in via
`OFE_WEB_HTTPS_ENABLE=1`. S3 HTTPS must independently fit its existing OTA slot;
this change does not enlarge partitions or approve the oversized S3 test build.

## Recovery and Device Check

2.1.61 has no working web listener, so it cannot receive a web OTA correction.
Use the exact board's USB build/upload path with HTTPS enabled. Confirm the COM
port, board revision and existing partition layout first. Do not erase flash,
reset certificates or write an arbitrary BIN at an assumed address. Preserve NVS
and the device identity; an ordinary no-erase upload with unchanged partitions
should retain the browser exception and HA fingerprint.

After upload, confirm:

```text
[HTTPS] SDK session tickets: disabled / not supported; HTTP keepalive enabled
[HTTPS] ready https://192.168.10.12/ SHA256=...
```

Then test browser login, HA polling, concurrent access, configuration save and
an update/download. Compare the HTTPS request/connection counters and CPU load
under the same polling workload as 2.1.60. Performance gains remain unmeasured
until this hardware check succeeds.

## Regression Coverage

The actual production startup helpers are extracted and compiled against SDK
test doubles for five feature-flag combinations, including the failed Arduino
configuration (mbedTLS on, ESP-TLS absent). Tests cover optional-ticket retry,
unchanged TLS/certificate/key, retry failure, unrelated errors and live handles.
These are host tests, not an on-device SDK startup test. Existing native crypto,
streaming-proxy and MQTT security tests remain applicable.
