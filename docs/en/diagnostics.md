# Alarms, Diagnostics and Troubleshooting

[Handbook](README.md) | [Deutsch](../de/diagnostics.md)

Applies to the [current firmware matrix](versions.md).
## Distinguish States
| Indication | Interpretation |
| --- | --- |
| OFE module offline | MCU cannot reach the node; error |
| local device disconnected | JBC/Weller/RS232/Modbus behind that node is absent |
| optional local warning muted | raw state remains, optional warning indication is suppressed |
| required selected output disconnected | remains an error even with optional warnings muted |
| missing main selection | warning; configure the intended path |
| invalid/stale data | not reliable healthy feedback |
The MCU supplies alarms to web, displays and integrations. Yellow is warning, red error; audio additionally prioritizes critical required-output faults.
## LEDs and Location
OFE green/white indicates established contact, red lost contact. Update uses blue/white, power saving purple/white and location alternating blue/white. EVT warning/error behavior follows the common alarm policy. Physical capabilities depend on the board; a virtual LED is not a free hardware GPIO.
OFE and local-device connections differ. Muting optional monitoring should not leave orange blinking for that same muted reason; real faults remain indicated.
## Read Bus Quality
Start with current online state and consecutive live misses. Historical timeouts can include intentional disconnections. Distinguish CRC/LEN/ESC parser errors, sequence mismatch, late replies and local-device timeouts.
Explicit scan removal clears that module address's diagnostics; ordinary offline/online transitions retain history. Global physical parser counters do not reset when a single module is removed.
OTA/restart-wait errors are counted separately from normal polling timeouts. An update may be followed by a reconnection window. Raw CRC/LEN/ESC errors are not hidden because maintenance is active.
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
Provide board/revision, firmware, uptime/reset reason, active transport, reproducible steps and synchronized MCU/module logs. Do not call a stack/watchdog cause proven without panic output or a coredump.
Do not make intentional shorts, baud stress or clock stress on unknown hardware part of ordinary troubleshooting.
