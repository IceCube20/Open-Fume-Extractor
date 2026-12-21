> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# MQTT TLS Ownership - 2.1.72RC

## Evidence

`LOG ESP32P4 2.txt` contains a heap-poisoning failure after approximately 18.5
hours uptime in the PoE 2.1.71 diagnostic run:

```text
CORRUPT HEAP: Bad tail at 0x4ff7c788. Expected 0xbaad5678 got 0x4ff7c688
assert failed: multi_heap_free multi_heap_poisoning.c:279 (head != NULL)
ELF file SHA256: de38c43ee
```

The exact cached ELF matches SHA-256
`de38c43eefc4f2ff89ad59a35b10fd7c9ed92c1291ae972e4a749488bbbbbdae`.
The saved return addresses resolve through `mbedtls_ssl_free`,
`stop_ssl_socket`, `NetworkClientSecure::connected`, `PubSubClient::connected`
and the MQTT task's connection check. The stack pointer lies within the recorded
MQTT stack. This is a damaged heap allocation detected during TLS teardown, not
a reported stack-canary fault. Its writer is not identified by the panic alone.

The preceding heap checks report intact memory and ample free RAM. Such periodic
samples cannot exclude corruption between samples or identify its writer.

## Confirmed Unsafe Access

The shared `/state` JSON builder queried `mqtt_client.connected()` without the
MQTT ownership lock to populate `mqtt_tls_verified`. Web/HA requests could
therefore touch the same client concurrently with the MQTT task or its synchronous
publish worker. In the actual installed NetworkClientSecure implementation,
`connected()` calls `read`, which calls `available`, which may close/free TLS on
an error. It is not a passive boolean read. The exact panic's MQTT TLS teardown
is consistent with this race; hardware follow-up is still required to establish
whether it accounts for every observed reset.

## Change

Only the existing MQTT owner publishes a precomputed, atomic TLS-verified boolean.
Web/HA only load that boolean and never access the live MQTT client. Disabled,
reconfigure, network-reconnect, invalid configuration, failed connect and ordinary
disconnect checks clear the value; a verified successful TLS connection sets it.
Plain MQTT remains false. The API key and boolean type are unchanged. Metadata
can lag a disconnect until the next MQTT service check; it is not a socket probe.

The owner reuses its existing connection checks: no new socket probes, Web-side
waits, task, queue or allocation are added. MQTT TLS verification stays enabled;
there is no certificate-policy bypass. HTTP/HTTPS defaults, task/core allocation,
stacks, priorities, publish rate and wire payloads are unchanged. No installed
Arduino, PubSubClient, mbedTLS or SDK source is patched. The prior stack reduction
and reset-cause display are retained.

The narrow source correction is shared by S3, P4 PRE-V3 and P4 PoE as 2.1.72RC.
Display and other module firmware do not need rebuilding for this change.

## Verification

Source guards reject any live MQTT transport access outside its owning module
and check lifecycle/reset integration in all three source profiles. Native tests
compile the actual atomic-cache helper and Web metadata expression, exercise all
TLS/verification/connection combinations, busy-client isolation and concurrent
cache updates. A reference with the former Web expression demonstrates the unsafe
probe in a controlled client stub, not a reproduction of the actual mbedTLS heap
overwrite. Existing MQTT wire/storage/worker and security tests remain required.

Target compilation and a long PoE hardware run remain acceptance work. Keep the
normal MQTT TLS, HA and browser workload unchanged for comparison. An isolated
2.1.72 PoE diagnostic copy may be prepared without overwriting 2.1.71 evidence;
keep its exact ELF/BIN and serial output. These local diagnostic folders may
contain private configuration and must not be published. No firmware is built,
flashed or released as part of this source correction.

On 2026-12-02, validation passed: 474 Python tests with one skipped; all three
actual metadata/cache native profiles; six existing MQTT storage-mode/capacity
runs with unchanged wire formatting; task-health policy/registry/monitor enabled
and disabled; USB/SD streaming/routes/census; and 200 concurrent synchronous
publish-worker handoffs. Both generated MCU profiles passed their checks.

The isolated diagnostic copy is prepared and byte/hash checked at
`tools/tests/build-checks/crash-2.1.72-poe/OpenFumeExtractorMCU_P4_POE/`.
Previous 2.1.71 evidence and its diagnostic source are retained unchanged.
No ESP target compilation, flash, SDK/library modification or publication was
performed. Hardware acceptance must cover the previously observed approximately
18.5-hour failure window with the same MQTT TLS, browser and HA workload.
