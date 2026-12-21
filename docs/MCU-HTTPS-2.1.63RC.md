> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# HTTPS Browser Poll Coordination (2.1.63RC)

The on-device follow-up found incomplete coverage of periodic logic-summary
and descriptor reads. See [the 2.1.64 correction](MCU-HTTPS-2.1.64RC.md).

Local test build, not a hardware-approved performance improvement. Do not flash
automatically: the maintainer requested build only for this iteration.

## Observed P4-PoE Snapshot

The 2.1.62 Ethernet snapshot reported 60% aggregate CPU, Core 0 at 80%, Core 1 at
40%, HTTPS task at 69% of one core, 644 HTTPS requests and 537 established TLS
connections. Native HA traffic was 0.0 requests/s in that measurement window.
The user confirmed a single browser page was open. Internal heap minimum was
about 8 KiB (the periodic diagnostic observed about 10 KiB).

These are cumulative connection counters, not a measured per-request handshake
trace. They show poor connection reuse, but do not alone identify every closure.
The HTML status page has independent state, LED, descriptor and header requests.
The current P4 TLS server has two sockets and SDK least-recently-used eviction.
[Espressif's acceptance logic](https://github.com/espressif/esp-idf/blob/v5.5.5/components/esp_http_server/src/httpd_main.c)
evicts an existing session at capacity when LRU purge is enabled. Browser request
overlap is therefore a supported hypothesis for the observed connection churn.

## Scoped Change

- Only HTTPS builds inject `WebHttpsPolling.h` into the shared browser script.
- Known small, read-only JSON polls are dispatched one at a time through full
  response-body completion. Waiting only for Fetch's header-level resolution
  would still let responses overlap and occupy several TLS sockets.
- Browser Web Locks coordinate same-origin tabs where supported. A local queue
  still works in browsers without Web Locks; other devices remain independent.
- Keep the original Response, Request, options, credentials and CSRF wrapper.
  Read a clone to completion; callers can still consume the original normally.
  The extra buffering is in the browser, not MCU internal heap.
- Bound the queue to eight entries and the cloned body drain to 512 KiB.
  Network failures and aborts release the queue; aborted queued work is not sent.
- Do not queue controls/POSTs, firmware transfers, file downloads, exports or
  remote origins. Do not reduce state/LED polling intervals or change animation.
- Do not increase TLS socket count, disable LRU protection, weaken TLS, reset
  certificates, change the C6 firmware or alter the native HA integration.

This is not a general network scheduler. It addresses the MCU's browser JSON
polls, not all resources, arbitrary uploads or an unlimited number of clients.
Two sockets can still be a constraint with several browser devices plus HA.

## Tests and Limits

`test_https_polling.cjs` executes the actual firmware script with streaming
responses. It covers full-body sequencing, original response/options semantics,
HTTP/remote/control/file exclusions, failure and abort recovery, bounded queues,
oversized bodies and cross-tab lock coordination. Existing CSRF tests pass.

`test_https_polling_browser.cjs` uses Edge and real local TLS with 37 KiB chunked
JSON responses and a two-socket LRU model. In its 36-poll scenario the baseline
created 14 connections and evicted 12; the coordinated version used one
connection, delivered all responses and evicted none. Two same-origin tabs then
made no additional TLS connections while polling. This model is not the ESP32
SDK, a P4 CPU/heap benchmark or proof of the exact device's closure cause.

## Hardware Comparison Still Required

After a separately approved installation, reload the MCU page with Ctrl+F5.
Let startup settle and capture two snapshots at least 30 seconds apart under
the same browser, MQTT, module and HA workload as before. Compare the deltas of
HTTPS requests/connections/errors, HTTPS task CPU, total/core CPU and internal
heap minimum. A much smaller connection delta with unchanged request cadence is
the acceptance signal. An old browser tab continues using its old JavaScript
until reloaded. No CPU reduction is claimed before that device measurement.
