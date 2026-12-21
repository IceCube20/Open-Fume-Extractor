> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Write-Only Switch Command Targets

MCU 2.1.54 separates write-only (WO) switch command targets from device readback
in the Universal RS232 and Modbus web controls. This applies to MCU-S3,
MCU-P4 PRE-V3 and MCU-P4 PoE.

## User Behavior

- A WO switch shows the last command target accepted by the module. It does not
  claim that a downstream device received or executed that command.
- Module-reported targets survive a browser reload or an MCU replacement while
  the module remains powered and retains its command shadow.
- An unknown target is shown as a dash, not as Off. The first action explicitly
  sends Off; later actions toggle the known target.
- Pending commands are disabled while sending. Old polling snapshots cannot
  immediately undo the pending indication. A failed request restores the prior
  indication; after a bounded grace period the module report wins.
- Module UID, profile descriptor and module uptime changes invalidate browser
  caches. Offline modules cannot be toggled.
- RO and RW entities still use actual readback. WO targets are not inserted into
  the readable entity cache.

This fixes misleading controls, not power-save policy. A retained On command
target can still prevent inactivity-based sleep even when no local device is
connected. Explicitly send Off when that output should no longer be requested.

## Firmware Requirements

Update the MCU to 2.1.54 and the applicable module:

| Module | Command-target bank available since |
|---|---|
| Universal RS232 | 1.0.79beta |
| Modbus RTU | 1.0.66beta |

For older module firmware, the MCU web UI can use the existing aggregate output
status only when there is exactly one entity with role `main_output_enable`.
It cannot reconstruct arbitrary auxiliary WO switch targets. Those remain
unknown after a fresh page load until a command is sent.

## Bus and API

An additional metadata entity is included first in existing bulk
`CMD_ENTITY_GET` responses. No extra polling transaction is required.

| Field | Encoding |
|---|---|
| Entity ID | 98 |
| Value length | 8 bytes |
| Age | 0 |
| Bytes 0..3 | Known-target bitmap, unsigned little-endian 32-bit |
| Bytes 4..7 | On-target bitmap, unsigned little-endian 32-bit |

Bit `id - 20` maps profile entities 20..51. Only writable, non-readable switches
with a valid command shadow contribute bits. RO/RW switches and buttons do not.
The complete TLV costs 12 bytes. Older MCU firmware ignores the unrecognized
metadata entity.

The MCU keeps this metadata separately from entity readback and exposes it in
each module's `/state` record:

- `universal_command_targets_supported`
- `universal_command_known_mask`
- `universal_command_on_mask`

Profile changes, module reconnect/restart and descriptor invalidation reset the
MCU metadata cache. An empty supported bank means unknown, not Off.

## Verification

Native tests exercise both production encoders and the MCU decoder, including
bit 31, frame bounds, malformed lengths and RO/RW exclusion. Browser tests cover
both module types on mobile/desktop, reload, failures, pending requests, late
responses, UID/profile/reboot changes and older module firmware.

Hardware acceptance still requires flashing the new builds, sending On,
reloading the page, sending Off and checking inactivity-based sleep separately.
