# MCU and Web Interface

[Handbook](README.md) | [Deutsch](../de/mcu.md)

Applies to the [current firmware matrix](versions.md).
## Status and Navigation
Status combines extraction, alarm centre, MCU system, signal paths and modules. Network/System contains networking, login, hardware information, MQTT, LEDs, power saving, P4 audio and backups. Updates, Bus Diagnostics, Logic Designer and P4 USB / SD have dedicated pages.
Auto/Light/Dark follows the browser or selected theme. Language selection survives reloads. Browser-local preferences do not automatically configure other clients. Wide tables can require horizontal scrolling on a phone.
## Networking
MCU-S3 uses WiFi. P4 MCUs prefer a ready Ethernet link and suspend WiFi while it is used; WiFi can take over after LAN loss. Check the active transport, link speed and IP. Configure WiFi and LAN separately; do not simultaneously assign the same static IP to two active devices or interfaces.
The LAN symbol visualizes link and activity. Its browser animation is not a direct readout of the physical port LED. NTP needs working routing and DNS; an address in the router alone does not establish web connectivity or time synchronization.
## Discovery and Addresses
Scan modules starts a foreground search; address assignment resolves shared factory addresses. Serial numbers identify modules across address changes. Explicit scan removal and rediscovery start that address's diagnostics afresh. Automatic background discovery does not replace checking the result.
A directly addressed MCU request establishes a module's green connected indication. Broadcasts alone are insufficient. Valid LED synchronization can maintain an already established link.
## Main Path and Extraction
Choose main input and output separately. All-JBC, individual JBC signals, native I/O and appropriately declared profile inputs are offered according to capability. An arbitrary entity is not automatically a main input.
Automatic output selection uses an eligible online module; manual selection stays explicit. Do not hide a missing required output by muting optional warnings.
Set and test Low/Medium/High/User, User power, Work/Stand after-run, optional after-run power, Stand Intakes and Continuous mode. Bounds come from the selected output. Some writes are delayed/coalesced to reduce flash wear.
## Module Controls
Module-owned aliases are reused in signal menus and integrations. Connection monitoring controls optional downstream-link warnings only. Raw state remains visible; offline OFE nodes and required disconnected outputs remain errors.
Locate toggles blue/white EVT blinking. Supported displays show a location dialog. Updates and critical conditions take priority; lost MCU refresh lets the indication expire.
## Power Saving and LEDs
Enable power saving and save the inactivity delay. Actual Work, input/output activity, traces, updates or foreground scans can wake it. Missing-address background searches should not continually reset the idle deadline. Normal OFE/EVT state remains recognizable at reduced brightness.
For unexpected wakeups, inspect real inputs, Continuous mode, rules, logic and enabled outputs, including write-only profile commands. Requested state and confirmed feedback are not equivalent.
## Backup and Restore
Download a JSON backup or save it to P4 USB/SD. It contains credentials and certificates: protect it. Restore is explicit and can restart the MCU. Recheck networking, selections, rules, integrations and display pairing afterward.
Back up module hardware profiles and audio separately; an MCU backup is not a full flash image of every device.
Continue with [automation](automation.md), [security](security.md), [integrations](home-assistant.md) and [audio](audio.md).
