> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# P4 Ethernet failover crash: 2.1.88RC

## Evidence

The PoE MCU running 2.1.87RC panicked with a load access fault after
`Ethernet unavailable; restoring WiFi fallback`. This is not a stack overflow
or a power-on reset signature.

The original PoE build ELF exactly matches the logged application digest:

```
aeb140d9757beadf95176a8fa31b0eb8e9111e4665f243f74ada5e2d5d8a6ea6
```

Decoded addresses:

| Address | Function | Source |
| --- | --- | --- |
| 0x4012fd7e | esp_netif_is_netif_up | esp_netif_lwip.c:1899 |
| 0x40188852 | join_group | mdns_networking_lwip.c:117 |
| 0x40188bdc | pcb_if_deinit_lwip (inlined) | mdns_networking_lwip.c:329 |

The SDK uses Arduino 3.3.12, IDF 5.5.5 and mDNS 1.13.1. mDNS caches
esp-netif handles. Previously WiFi mode changes could destroy interfaces while
mDNS was still running; later mDNS teardown could dereference an old handle.
The decoded crash is consistent with that lifecycle error.

## Correction

- Stop mDNS before WiFi mode changes or removal of the setup AP.
- Restart it after the transition when an interface is reachable.
- Keep an already running mDNS service across ordinary IP/link events.
- Apply the same wrapper to WiFi scans, setup and LAN preference/fallback.
- Share the correction across S3, P4 PRE-V3 and P4 PoE source trees.

No installed SDK or Arduino library was modified. Settings, certificates,
LAN preference and OTA safety checks are unchanged.

## Verification

- Native lifecycle tests execute extracted production functions for S3 and P4.
- The P4 fixture passes 1000 LAN/WiFi round trips with interface-lifetime checks.
- AP transitions, scans, failed mode changes and failed mDNS startup are covered.
- Actual pinned P4 compiler syntax checks pass for PoE HTTP, PoE HTTPS and
  PRE-V3 HTTP. These are not full linked firmware builds.
- Python regression suite: 518 tests, no failures, one skipped.
- Both generated P4 source trees pass preparation checks.

Hardware verification remains required: compile and install 2.1.88RC for the
correct board, repeatedly unplug/reconnect LAN, and verify WiFi fallback,
Ethernet preference, web access and `.local` discovery without a reset.
