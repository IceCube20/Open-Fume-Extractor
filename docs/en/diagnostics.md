# Alarms, Diagnostics and Troubleshooting

[Handbook](README.md) | [Deutsch](../de/diagnostics.md)

Applies to the [current firmware matrix](versions.md).
## Distinguish States
| State | Actual alarm behavior |
| --- | --- |
| OFE module offline | Explicit Module offline error for a known node that is no longer reachable |
| local device disconnected | Module-specific message, e.g. JBC station disconnected or Weller link disconnected; optional links warn only when monitoring is enabled |
| optional local warning muted | A setting, not a separate alarm: raw state remains while the optional connection warning is suppressed |
| required selected output disconnected | Device connection error remains even when optional warnings are muted, not only while the fan is running |
| missing/unavailable main selection | Warning for a missing or unavailable main input/output |
| invalid/stale data | No generic MCU alarm with this name. Validity/freshness is evaluated per data type; unknown data is not automatically healthy feedback |
This is a state overview, not a list of literal alarm messages. See [alarm generation](../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/WebStatus.inc.h) and [alarm policy](../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/ModuleAlarmPolicy.h).
The MCU supplies alarms to web, displays and integrations. Yellow is warning, red error; audio additionally prioritizes critical required-output faults.
## LEDs and Location
OFE green/white indicates established contact, red lost contact. Update uses blue/white, power saving purple/white and location alternating blue/white. EVT warning/error behavior follows the common alarm policy. Physical capabilities depend on the board; a virtual LED is not a free hardware GPIO.
OFE and local-device connections differ. Muting optional monitoring should not leave orange blinking for that same muted reason; real faults remain indicated.
## Read Bus Quality
Start with current online state and consecutive live misses. Historical timeouts can include intentional disconnections. Distinguish CRC/LEN/ESC parser errors, sequence mismatch, late replies and local-device timeouts.
Explicit scan removal clears that module address's diagnostics; ordinary offline/online transitions retain history. Global physical parser counters do not reset when a single module is removed.
OTA/restart-wait errors are counted separately from normal polling timeouts. An update may be followed by a reconnection window. Raw CRC/LEN/ESC errors are not hidden because maintenance is active.

Prepared change for MCU 2.2.7RC: module OTA recovery requires INFO followed by a validated status reply before normal timeout accounting resumes, still limited to 15 seconds. [Behavior and test notes](../Firmware-OTA-Recovery-2.2.7RC.md).
Starting with 2.2.9RC, [coordinated admission windows](../Coordinated-Join-2.2.9RC.md) replace unsolicited physical boot announcements. Admission replies can still collide with each other inside a search window; UID-prefix search splits those groups. Distinguish such discovery parser errors from lost ordinary replies. Old running nodes also need updating.
## Trace and Export
Select the appropriate OFE or local trace and capture a short meaningful interval. CSV/JSON include decoded fields and raw data where the protocol is known. Export to browser or P4 USB/SD.
Before sharing, review IPs, serial numbers, credentials and identifying device data. An MCU configuration backup is not an appropriate public diagnostic attachment.
## Common Cases
| Problem | Check first |
| --- | --- |
| empty scan | power, GND, A/B polarity, line/termination, transceivers, one MCU only |
| OFE online, device disconnected | separate local wiring, levels, baud/parity, slave address |
| zero RPM | tach GPIO, pulses/revolution, actual motion, startup grace/demand |
| minimum-RPM fault | threshold versus actual lowest operating speed |
| USB detected, not Ready | configuration/MSC/mount rather than just device count |
| WiFi display late replies | reception, capture window, transport/mutex diagnostics before blanket timeout increases |
| missing time | route, DNS, NTP; an IP alone is insufficient |
| HTTPS failure | correct build, URL scheme, certificate, serial startup log |
Send-side `errno 12 / ENOMEM` means allocation failed on that send path, not necessarily a permanently exhausted general heap.
## Useful Bug Report
For `resetinfo`, `faults`, `crash` and core-dump downloads through MCU CLI, see [reset and crash diagnostics](node-crash-diagnostics.md). This covers the MCU itself and all updated modules/displays.

Provide board/revision, firmware, uptime/reset reason, active transport, reproducible steps and synchronized MCU/module logs. Do not call a stack/watchdog cause proven without panic output or a coredump.
Do not make intentional shorts, baud stress or clock stress on unknown hardware part of ordinary troubleshooting.
