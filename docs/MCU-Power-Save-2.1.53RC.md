> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Power-Save Configuration: MCU 2.1.53RC

## Report and Evidence

The owner reported a Firefox `NetworkError when attempting to fetch resource`
when applying power-save settings on MCU-P4 2.1.52RC-Developer. The supplied
state snapshot showed `power_save_enabled=false` and `power_save_idle_min=1`.
Thus a configured one-minute delay did not mean power save was enabled.
The snapshot alone did not identify why the HTTP connection failed. Inspection
of the installed Arduino WebServer parser then found its 32-field multipart
limit. The shared configuration form can exceed it with static IPv4 fields and
enabled options; the multipart parser aborts before the endpoint is invoked.

## Scoped Change

The power-save button now sends a small URL-encoded POST containing only the
enabled flag, idle delay and CSRF token, rather than a multipart copy of the
whole Network/System form, including unrelated credentials and certificates.
The existing LED, MQTT and web-login save requests also use URL encoding instead
of multipart, avoiding the same parser limit without changing their field semantics.
The existing authenticated endpoint and verified NVS storage remain unchanged.
The browser requires a successful HTTP response and `ok:true` before displaying
Saved. Input validity, CSRF, HTTP and connection errors remain visible.

This shared web change is included in MCU-S3, P4 PRE-V3 and P4 PoE profiles.
It does not change sleep conditions, suppress real activity or override a rule
that explicitly inhibits Eco. Hardware confirmation of the reported network
failure is still required after installing the updated MCU firmware.

## Verification

- `node tools/tests/test_power_save_config_browser.cjs` exercises the actual
  configuration JavaScript on desktop/mobile against a local HTTP fixture:
  enable/disable, delay, bounded request, unrelated-field exclusion, CSRF,
  validation, network/storage errors and rejected success responses.
- The native power-save scheduler tests cover entry after one minute, wake-up,
  module synchronization, exclusion states and timer rollover.
- After updating hardware, enable power saving, set one minute and apply.
  Reload and verify `power_save_enabled=true` and `power_save_idle_min=1`.
  Then test inactivity and wake-up with safe loads. A genuinely active module
  output can still keep the system awake; this is separate from saving settings.
