> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Module Management Controls

MCU-S3, MCU-P4 PRE-V3 and MCU-P4 PoE firmware 2.1.86RC expose the existing
locating and optional connection-warning settings through MQTT and the native
Home Assistant API. Module firmware does not need to change for this addition;
locating still requires a module that advertises `CAP_MODULE_LOCATE`.

## Controls

| Setting | German caption | Availability |
| --- | --- | --- |
| Locating | Lokalisierung | Modules advertising locate support, including displays |
| Connection monitoring | Verbindungsueberwachung | JBC FAE/USB, Weller, Universal RS232 and Modbus peripheral links |

Both are on/off switches so locating can also be explicitly stopped. The state
comes from the MCU, not an optimistic browser or HA toggle. Offline modules and
the target of an active module update cannot be controlled through these paths.
Turning off optional connection warnings does not suppress required-output
connection errors, hardware faults or OFE-bus failures.

Since MCU 2.1.87RC (MQTT) and integration 0.1.33rc2 (native HA), both switches
belong to Diagnostics, like Restart. Existing entity IDs remain unchanged.
The MQTT discovery signature changes so saved discovery metadata is refreshed.

## MQTT

Discovery adds `locate` and `connection_warnings` switches only when supported.
For module address `0x20`, using the configured MCU-specific base topic:

- `<base>/cmd/module/20/locate`: `ON` starts, `OFF` stops locating.
- `<base>/cmd/module/20/connection_warnings`: `ON` enables optional link warnings,
  `OFF` disables them.
- `<base>/module/20/state` reports `locate_active` and
  `connection_warnings_enabled` as JSON booleans.

Invalid payloads are ignored. Commands use the existing owner-task command queue
with the module UID. Discovery manifest keys are appended, preserving prior
retained-entity identities and cleanup. Display controls do not depend on CPU
telemetry or a connected peripheral.

## Native Home Assistant

Integration 0.1.33rc1 introduced the switches; 0.1.33rc2 places them in the
Diagnostics group. OFE dashboard cards show them only when Show diagnostics
is enabled. MCU `/state` advertises `ha_module_controls: true`; older
firmware does not expose unsupported actions. No extra polling is introduced.

The authenticated, CSRF-protected `/ha/control` endpoint accepts the actions
`module_locate` and `connection_warnings`, each with `enabled=0` or `enabled=1`,
plus the current `addr` and hardware `uid`. Existing UID/address, online and
update guards apply before dispatch to the same handlers used by the web UI.

Only MCU firmware and the HA integration need updating. No release is published
or hardware flashed by preparing these changes.
