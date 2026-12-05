# JBC USB Lifetime Native Tests

Run from the canonical firmware root:

```cmd
python tools\tests\check_jbc_usb_native.py
```

The runner extracts the USB transport section from the current canonical
`Module/JbcUsbModule/JbcUsbModule.ino` and compiles it, including the production
`src/OfeUsbLifetime.h`, with MSVC and fake USB/FreeRTOS APIs. No target compiler,
flash, device, SDK edit, or generated release copy is used.

Coverage: normal and asynchronous completion; failed submit; control IN/OUT and
bulk deadlines; late completion; 10,000 refused requests without new allocation;
successful, delayed and failed cancellation; RX resubmission and close races;
failed transfer free, interface release and device close; tick wrap; resource,
host install, client registration, first/second task creation and power failures;
bounded startup drain; cleanup failure and refusal to retry partial startup.

Fake free/interface-release/device-close assert that no submitted transfer is
still pending. Fake endpoint cancellation and teardown assert execution in the
client worker service, not the loop's module-state critical section.

API basis: installed S3 package `esp32s3-libs/3.3.12`, IDF 5.5.5.
`usb_types_stack.h` documents `timeout_ms` as unsupported. `usb_host.h` requires
completion before free; halt/flush apply to claimed-interface endpoints and do
not provide a documented EP0 cancel. That header also declares
`root_port_unpowered` and `usb_host_lib_set_root_port_power(bool)`.

Timeout retains at most one control, TX and RX transfer, disables new traffic,
and requests deferred teardown. Only callback completion (or failed submission)
returns ownership. Failed frees retain the slot. Bulk cancel is attempted once;
failure never authorizes free. If EP0 or a failed bulk cancel never completes,
USB intentionally remains disabled with the fixed retained allocation/device
until completion or restart. SDK cancellation/close calls can themselves block;
they run in the client worker behind a guard that the loop only tries without
waiting. Existing synchronous caller deadlines remain bounded (control 1200 ms,
bulk caller-specified) and may still hold the existing module-state guard.

Limitations: fake scheduling is deterministic, not an SMP/USB hardware model;
actual RTOS task parking/deletion and controller cancellation timing need target
validation. No compatibility claim is made for older SDKs. No target build was
performed at the owner's request.
