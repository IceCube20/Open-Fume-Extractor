# OFE Bus and Local Interfaces

[Handbook](README.md) | [Deutsch](../de/bus.md)

Applies to the [current firmware matrix](versions.md).
## Physical OFE Bus
250000 baud, 8N1, half-duplex RS485 with automatic direction control in the intended transceivers. Use one MCU, addressed nodes, common signal ground, a line rather than a large star, and 120-ohm termination only at the two physical ends.
GPIO TTL, RS485 A/B, true RS232 and USB are different electrical interfaces. Each node needs the appropriate interface. Resolve conflicting vendor A/B labels from their documentation, not intentional short-circuit experiments.
## Identity and Discovery
Distinguish UID/serial number, module type, address and capability. Assignment may change addresses; serial numbers provide identity. Resolve shared factory addresses through the supported assignment flow, not competing searches by independent MCUs.
A directly addressed request establishes module connectivity. LED-sync broadcasts do not replace successful initial contact. Planned maintenance/reconnection is accounted separately from ordinary polling loss.
### Prepared Join Windows From 2.2.9RC
All updated modules/displays wait for an MCU invitation, including at cold boot. The MCU opens a short 64-ms admission window about every five seconds; multiple new peers may need further windows and UID-prefix splits. Normal control runs between windows. A node transmits at most one matching response per grant; expiry and the next MCU frame revoke stale discovery replies.
Automatic detection and manual scanning remain available. Display WiFi session establishment is independent. Update the MCU first, then every module/display: old running node firmware can still send unsolicited announcements. Included in release 2.2.9RC and its associated node versions. [Versions, protocol and test procedure](../Coordinated-Join-2.2.9RC.md).
## Local Device Buses
| Module | Local default connection |
| --- | --- |
| JBC FAE Bus | 250000 baud, 8E1 |
| JBC USB | CP210x USB, underlying UART 500000 baud, 8E1 |
| Weller | 1200 baud, 8N1, correct voltage interface |
| Universal RS232 | 9600 baud, 8N1 before profile override |
| Modbus RTU | 9600 baud, 8N1 before profile override, separate RS485 |
OFE and the attached-device protocol can use different rates/framing. A local-device fault does not automatically imply a faulty OFE transport.
## Bounds and Diagnostics
Fixed packet bounds and short background work avoid unbounded control-loop work. WiFi displays use an authenticated tunnel with bounded outstanding requests; radio latency is not RS485 response time.
Evaluate ordinary polls, maintenance/OTA requests, late responses and physical parser errors separately. Check wiring, termination, ground, power and transceivers before blanket timeout increases.
A software bus-error counter is not electrical proof of a short circuit. Software cannot guarantee unknown transceiver limits.
Continue with [diagnostics](diagnostics.md), [hardware](hardware.md) and [developer reference](reference.md).
