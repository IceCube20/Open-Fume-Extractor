> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Display transport diagnostics

For the newer P4 interrupt-watchdog observer, see
[P4 timer / interrupt diagnostics](P4-Display-Timer-Diagnostics.md).

Available on the S3 RGB 800x480 (1.4.80RC) and P4 RGB 800x480 (1.0.37RC).
These are local serial CLI counters, not an extension of the MCU WLAN timing protocol.

1. Connect the display and let its network session settle.
2. Enter `busdiag reset` in its serial monitor.
3. Keep the MCU WLAN timing measurement active and reproduce the normal workload.
4. Enter `busdiag` on each display and capture the MCU diagnostic snapshot at the same time.

`busdiag` prints sample count, average, maximum, age of maximum and counts strictly
above 10/50/100 ms for:

- `status-mutex`: elapsed time around the transport's status mutex acquisition.
- `detail-mutex`: elapsed time around the transport's detail mutex acquisition.
- `bus-poll-gap`: interval between entries into the OFE/UART/WLAN poll batch.
- `wifi-rx-gap`: interval between nonblocking `recvfrom` calls during an established session,
  including empty socket polls. Disconnects and the first poll after reconnect are excluded.

`retry-deferrals` counts polls deferred while a failed reply is being retried; it
does not count lost packets or retries themselves. A receive gap is not packet age
and does not distinguish radio delay from network-driver queues. Mutex timing is
wall-clock time, including preemption, not pure CPU time; subsequent model copies
and command handling are excluded from the mutex measurement.

## Bus maximum context

The `BUS PEAK` lines are frozen together with the largest `bus-poll-gap`, not
read from the current session when printing. They contain:

- The last frame entering the dispatcher: CMD, SEQ, source, destination and WLAN/RS485.
  This may also be a frame addressed to another device; destination is explicit.
- `age-at-peak`: age of that frame at the end of the record interval, not at print time.
- `seen-in-gap`: whether that frame entered the dispatcher between those two poll
  entries. Zero means the last frame is older and is not evidence of a blocking handler.
- `poll-start` and `next-poll-start`: WLAN/session snapshots bracketing the interval.
- Phase: unknown, wired, unconfigured, link-down, resolving, hello, proof,
  connected, wired-ota or wired-holdoff (automatic mode's RS485 preference).
- Mode, WiFi link, socket, pending reply retry, scan, settings save and OTA flags.
- `gen`: local diagnostic generation, incremented on transport session reset and
  accepted READY. `session-change=1` detects these changes even when both endpoint
  snapshots already say connected. It is not a session ID and contains no nonce,
  pairing key, password or device UID.

Only a strictly larger record replaces this context; `busdiag reset` clears it.
This is context, not proof that the last command caused the pause. The WLAN
snapshots are taken at poll entries, not a complete history of driver events;
worker link/scan/save flags and bus-owned session fields have separate owners.

Counters include intentional pauses from OTA and settings writes. Reset after
those operations when investigating ordinary-operation stalls. The two gap metrics
overlap and must not be added together. The unsigned microsecond clock handles wrap
for intervals shorter than approximately 71 minutes.

Storage is fixed-size RAM, snapshots/resets use short critical sections, and no
logging or heap allocation occurs while sampling. Printing is on demand from the
CLI without taking the GUI lock. Rendering, mutex ownership, send retries and
response deadlines are unchanged. Firmware compilation and on-device overhead
measurements remain necessary before release.
