> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Complete Status Poll Coordination (2.1.64RC)

Local test build only. No automatic flash or GitHub publication.

## Observation and Missing Coverage

The supplied 2.1.63 snapshot showed 38% aggregate CPU and 14% HTTPS task CPU,
but the user reported further peaks near 60%. It contained 779 requests and
235 TLS connections, with native HA now active at 1.2 status requests/s. The
earlier 2.1.62 snapshot had HA idle. These are different workloads and cumulative
totals, not a controlled CPU benchmark or a time series proving spike causes.

Inspection found a specific gap: `loadLogicSummary()` refreshes the status page's
logic summary every five seconds. It requests `/logic/list`, then uses
`Promise.all` for each used `/logic/json?slot=...` definition. The snapshot has
three definitions, including a disabled definition that is still displayed.
Those URLs were absent from the 2.1.63 HTTPS poll gate. The `/descriptors` read
was also absent. These requests can overlap the existing coordinated polls.

The native HA API already serializes its requests through one API lock and a
reused client session. It has not been changed or slowed for this correction.

## Change

Add `/logic/list`, `/logic/json` and `/descriptors` to the existing HTTPS JSON
poll gate. Load the status summary's definitions sequentially on HTTPS so all
32 supported definitions fit the bounded eight-entry gate and hot polls can
interleave. Preserve parallel reads on HTTP. Suppress overlapping summary loads
and release that guard on errors. Keep the same two TLS sockets, polling intervals, browser animations,
authentication, CSRF checks, bounded clone/queue and control/file exclusions.
The firmware's normal HTTP mode is unchanged.

## Regression

The new real-Edge TLS test extracts the actual `loadLogicSummary()` function,
not an approximation of its Promise.all behavior. It exercises three used
definitions, descriptor reads, state, LED, USB and header polls alongside a
separate, serialized HA-like client against the two-slot LRU test server.

In a recorded local comparison, the partial 2.1.63-equivalent gate produced 42
connections and 40 evictions. With the complete gate, all browser reads, all three definitions
and HA reads succeeded on two total connections without evictions. This is
a local transport regression with a simplified server, not an ESP32 SDK test,
an on-device CPU/heap measurement or proof of every device closure cause.
The full variant also loaded all 32 definitions alongside state and LED reads.
A separate actual-function test verifies unchanged HTTP parallelism, the existing
five-second cache, selected/name metadata and recovery after failed definitions.

The source regression now explicitly requires all status-summary read URLs in
the gate so a future independent poll is less likely to escape these tests.

## Device Validation Still Needed

Install only after separate approval; reload the page with Ctrl+F5. Compare
request/connection/error deltas and task CPU over at least 30 seconds with the
same browser and HA workload. A single 38% snapshot does not explain a reported
60% peak: capture the runtime section during a high period too. No persistent
CPU or heap improvement is claimed before that hardware measurement.
