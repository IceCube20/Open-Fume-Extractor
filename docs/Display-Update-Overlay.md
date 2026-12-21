> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Firmware update visibility from connection setup

Prepared versions: QSPI 320x480 1.4.57RC, ST7796 320x480 1.0.67RC,
S3 RGB 800x480 1.4.86RC and P4 RGB 800x480 1.0.46RC.

Connection setup is an overlay on LVGL's top layer. Loading the firmware-update
screen alone cannot remove it. The GUI-owned update-screen helper now closes
connection setup before updating labels, switching screens and flushing progress.
Closing also deletes the panel timer, keyboard and child dialogs. Unsaved fields
are discarded, not applied; saved WiFi and pairing settings remain unchanged.

Opening connection setup is blocked during a local firmware transfer and while
its successful-update reboot is pending. No LVGL deletion is performed by bus or
WiFi worker tasks. Transfer handling, ACKs and progress throttling are unchanged.

Hardware regression checks for all four displays, with RS485 and WiFi OTA:

- Start a local update with connection setup open; progress must become visible.
- Repeat with an active text keyboard, an open network dropdown or a pairing dialog.
- Tap the connection icon during transfer; setup must not cover progress again.
- Abort the update; the existing result screen and return-to-Home behavior must work.
- Confirm connection setup can be opened again after abort and return to normal use.
- Confirm an update starting on Home still works normally.

Source regression tests cover closure order, GUI deferral, timer cleanup and the
reopen guard. Hardware compilation and flashing are left to the owner.

## Transfer label

QSPI 1.4.58RC, ST7796 1.0.68RC, S3 RGB 1.4.87RC and P4 RGB 1.0.47RC
replace the fixed RS485 detail with the actual local OTA transport: WiFi/WLAN
or RS485, in both languages. The route is captured atomically from the incoming
FW_BEGIN and confirmed from the acquired update transport before flash setup.
It remains available for deferred GUI draws after completion or failure, even
when the live transport lock has been released. The next update replaces it.
The initial, inactive screen text is transport-neutral; external module update
text, transfer handling, acknowledgements and rendering remain unchanged.
