> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Display orientation: live 0 / 180 degrees

Prepared versions: MCU 2.1.90RC, QSPI 320x480 1.4.53RC, ST7796 320x480
1.0.63RC, S3 RGB 800x480 1.4.82RC, P4 RGB 800x480 1.0.39RC, and native
Home Assistant integration 0.1.34rc1. Source and syntax checks are not complete
firmware builds or an on-device qualification.

## Controls

- Display System menu: **Display / Orientation**, 0 or 180 degrees.
- MCU Status page: **Orientation** in each supported display's module card.
- Native Home Assistant: the display's **Orientation / Ausrichtung** select entity.
- MQTT discovery: the display's orientation select, command action `display_rotation`.
  Discovery choices and state are `0\u00b0` and `180\u00b0`; commands also accept
  plain `0` and `180`. Existing MCU-specific discovery identities are unchanged.

The choice is saved on the display in the `display` namespace, key `orient`.
With no saved choice, the original board/render-profile orientation is retained
(including the S3 RGB's existing 180-degree default). Other MCU settings are not
changed. A failed storage write does not queue a rotation. Repeated same-target
commands while a change is pending are idempotent and do not write flash again.

## Live Change

The bus or GUI event only persists and queues the request. The GUI task performs
the change between refresh passes, after finishing any previous LCD transfer.
The backlight is briefly blanked, touch state is reset and held until release,
and the entire screen is invalidated and redrawn before restoring the backlight.
No normal display/MCU restart or WLAN reconnect is requested.

RGB DIRECT profiles use FULL at 180 degrees because completed FULL buffers can
be reversed without corrupting LVGL's partial-damage synchronization. Returning
to 0 degrees restores DIRECT when that was the preferred profile. The first
DIRECT frame is a complete redraw so old rotated sync areas cannot be copied.
Existing framebuffers and LVGL buffer order are retained; they are not rebound
or reallocated for the change. FULL at 180 degrees can reduce frame rate.

The S3 hybrid path keeps its existing partial/tile pipeline and remaps its
damage rectangles with the orientation. QSPI/SPI displays reverse only their
partial tiles and remap their destination rectangles; their panel configuration
and transfer paths are unchanged. Touch uses the matching orientation.

Application is deferred during module/MCU update indication or an active display
benchmark. Existing guarded renderer failure handling is retained: an actual
rendering fault may still trigger its pre-existing recovery/restart policy.

## Wire Compatibility

`CMD_SET_STATE` display-settings payloads still accept legacy lengths 3, 4 and 6.
Length 7 appends rotation at byte 6: 0 or 180, with 255 meaning unchanged.
The complete extended payload is validated before applying any setting.
The response appends the stored/selected orientation at byte 7 (length 8).
Display telemetry appends selected orientation, active orientation, and pending
at bytes 27, 28, and 29. Earlier fields are unchanged.

The MCU exposes controls only after receiving valid extended telemetry. It never
silently falls back to a legacy command when rotation was explicitly requested,
and verifies the rotation echo. `/state` reports `display_rotation_supported`,
and, when supported, `display_rotation`, `display_rotation_active`, and
`display_rotation_pending`. The selected setting may differ briefly from active
while the GUI finishes an update/benchmark or the previous display transfer.

## Verification

Host tests cover state handoff, invalid values, concurrent saving, storage failure,
persistence, same-target retransmission, pixel reversal, and the actual runtime
helper's drain/invalidate/redraw ordering for all four display families. The
actual MCU settings method is tested for legacy requests, capability checks,
echo validation, offline devices, and active OTA.

A host test runs the installed LVGL synchronization function with a controlled
triple-buffer fixture to check stale FULL-to-DIRECT sync areas and subsequent
repair. This is not an LCD/DMA emulator. SDK checks are syntax-only.

Before a release, manually verify 0 -> 180 -> 0 on each board: touch in all
corners, scrolling, live module data, WLAN/RS485, retained selection after reboot,
and switching from both the local menu and MCU/HA/MQTT. Look for mixed-orientation
frames or ghosting and compare 0-degree FPS before/after. The owner performs
firmware compilation, flashing and this hardware validation.
