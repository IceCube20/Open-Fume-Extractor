> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Display Handoff And NeoPixel 2026-11-28

Follow-up to [the three module corrections](Firmware-Edge-Fixes-2026-11-28.md).
No ESP builds, flashing or publication were performed. MCU sources and diagnostic
snapshots are unchanged. Target compilation and hardware tests remain pending.

## Display Command Mailbox

All four displays publish event type and signed value as one packed 32-bit word
protected by a short FreeRTOS portMUX critical section. Both DISPLAY_STATUS and
DISPLAY_EVENT consumers atomically
take the pair before building/sending the response. They no longer clear shared
event fields after sending, so a newer publication during send remains pending.
Pairing reset clears the word atomically.

This preserves the previous single-slot latest-pending-input-wins policy. It is
not an event FIFO: multiple inputs published before the next take can still
coalesce, including toggles. No retry/acknowledgement protocol was introduced.
The fix removes mixed type/value pairs and the post-send clear race, without
allocation, a task mutex or a new queue. The critical section covers only the
word load/store, never transport or rendering. Xtensa can report
ATOMIC_INT_LOCK_FREE as 1, so no always-lock-free std::atomic assertion is used.
It does not synchronize the separate
large selected-module detail records.

| Display source | New version |
| --- | --- |
| DisplayModule_320x480 | 1.4.44RC |
| DisplayModule_ST7796_320x480 | 1.0.54RC |
| DisplayModule_800x480 | 1.4.60RC |
| DisplayModule_P4_800x480 | 1.0.23RC |

P4 generation and the RGB SRAM trial were synchronized, without replacing
unrelated local edits or regenerating MCU crash-diagnostic snapshots.

## Installed NeoPixel Dependency

With explicit filesystem approval, the installed Arduino library
`C:/Users/User/Documents/Arduino/libraries/Adafruit_NeoPixel/esp.c`, version
1.15.6, received one added `xSemaphoreGive(show_mutex)` immediately before the
RMT-initialization failure return in the ESP-IDF5 implementation. No other
library path was changed. This restores the release paired with the successful
take and permits subsequent attempts. It does not address other possible
library/SDK resource failures or change normal timing or rendering.

This library is shared by other Arduino projects on this machine. Already built
firmware is unaffected; rebuild firmware using that library to include the fix.
Updating/reinstalling the library can overwrite the local correction. Keep the
reviewed patch reproducible rather than assuming every installation has it:

```text
tools/dependencies/neopixel-1.15.6-rmt-mutex.patch
python tools/dependencies/neopixel_mutex.py C:/Users/User/Documents/Arduino/libraries/Adafruit_NeoPixel
```

The checker is read-only and deliberately rejects unknown versions/failure
branches. Other library versions require review; it is not a generic patcher.
The patch file is supplied for maintainers and is not automatically applied to
dependencies on other machines or release builders.

## Validation

`python tools/tests/check_display_mailbox_native.py` exercises each display's
actual DISPLAY_EVENT response function with the production mailbox header:
signed-value range, empty/reset/latest-wins behavior, publication during send,
and two concurrent producers with a consumer. Source checks cover both take
sites and absence of the old shared event variables.

The same suite compiles the actual installed NeoPixel IDF5 implementation with
controlled SDK substitutes. The uncorrected baseline reproduces retained mutex
ownership. The corrected version passes allocation/RMT-init/pin-switch failure,
retry and zero-length cleanup tests. The suite was rerun after changing the
installed library. Existing display allocation/editor/OTA and fault-decoder
native suites also passed. Native tests are not ESP target builds.
Python discovery completed successfully: 469 tests, one skipped.

## Still Open

The later [JBC USB state-wait correction](Firmware-Usb-State-Wait-2026-11-28.md)
removes the explicit USB completion/discovery-delay waits from the state lock.
The UART and display-detail items below are unaffected.

- Display selected-detail records still need synchronized snapshot publication
  between GUI and transport; the atomic command mailbox is a separate fix.
- Universal/Modbus UART and JBC USB protocol waits still hold shared state locks
  on some paths. Releasing those locks alone is unsafe: OTA/configuration can
  intervene while IO is running. A separate owned IO request/state design and
  cancellation/failsafe tests are required.
- Continue hardware stack/heap monitoring and physical interrupted-update,
  reconnect and fault-path testing.
