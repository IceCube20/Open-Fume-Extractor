# Changelog

## 2.8.3-Preview

- Fix UART driver allocation pressure: result flags reduce the maximum
  auto-result allocation by 23,520 bytes; event queues scale with packet size.
- Keep UART drivers and buffers for the whole measurement instead of
  deleting/reinstalling them at each baud step.
- Configure both UARTs before arming RX; clear setup transients separately.
- Explicitly enable frame/parity/break error interrupts and preserve FAIL
  handling for measured errors, full queues and late stage errors.
- Report the exact UART initialization step/error, free heap and largest block.
- Ignore stale wizard poll responses across measurement starts.
- Use reference profile 3 / wizard schema 7; remeasure old references.
- Keep passwordless OTA, inventory IDs, metadata and user records unchanged.

## 2.8.2-Preview

- Initial UART-aware FAIL verdicts, TX checks, queue-saturation checks,
  late-error invalidation, TTL checks and legacy UNVERIFIED status.
- Integrated into the OFE project with native/browser tests and ESP32 builds.

## 2.8.1-Preview

- OFE-style network page, passwordless Update tab, editable inventory and
  shortened display IDs, responsive wiring diagrams and DE/EN UI.
