# Home Assistant and MQTT

[Handbook](README.md) | [Deutsch](../de/home-assistant.md)

Applies to the [current firmware matrix](versions.md).
## Native Integration
The integration bundled with this release is 0.1.34rc1. Its release cycle is independent of MCU 2.2.1RC.
1. Add the [integration repository](https://github.com/IceCube20/Open-Fume-Extractor-Home-Assistant) as a HACS custom repository, category Integration.
2. Install, restart Home Assistant and add Open Fume Extractor under Devices & services.
3. Enter the MCU address and web credentials. No MQTT broker is required.
4. For HTTPS, configure certificate verification or the correct certificate fingerprint; see [security](security.md).
An existing manual installation can move to HACS without deleting devices, entities or automations. The repository is not automatically in the default HACS catalogue.
## Updates and Dashboard
Polling interval is 0.5-60 seconds, default 5 seconds. This is a sampling target, not a guaranteed end-to-end latency; MCU, network, bus and HA processing contribute. Distinguish slow entities from a slowly animated card.
Create the automatic OFE dashboard under Settings > Dashboards > Add dashboard > Community dashboards. It follows module inventory. The OFE overview also works in your own dashboard. Test column selection with sufficient width; a parent HA layout can constrain the card.
Controls follow capability and availability. Locate and Connection monitoring belong in Diagnostics alongside Restart. Check device management for missing/disabled entities first. Fully reload frontend resources after updating; YAML-managed resources may require manual maintenance.
OFE/EVT animations respect the client's reduced-motion preference. Correct colors without movement on just one PC can therefore be an OS/browser setting.
## MQTT
1. Enter broker address, port and credentials and enable MQTT.
2. Supply the correct trusted CA for TLS. Missing/invalid CA does not silently permit an insecure TLS connection.
3. Prepare/enable Home Assistant Discovery; the normal prefix is `homeassistant`.
4. After saving, check MCU/module devices, serial numbers, names and entities.
MQTT and native HA are independent integrations. MQTT TLS does not enable web HTTPS. Each MCU needs a distinct identity; when multiple MCUs are used, investigate mixed topics/serial numbers without deleting another MCU's Discovery records.
Modules are separate devices with aliases and profile entities. Respect availability and withdrawn descriptors; do not replace a missing measurement with an invented default.
## Troubleshooting
Verify the MCU IP in a browser, HTTP/HTTPS scheme, login and targeted HA logs. Reconfigure after switching HTTPS back to HTTP; an old pin must not permanently force HTTPS.
Browser certificate exceptions and HA trust are independent. Never post whole backups, broker passwords or private keys in public reports.
