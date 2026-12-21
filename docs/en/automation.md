# Signal Routing and Logic Designer

[Handbook](README.md) | [Deutsch](../de/automation.md)

Applies to the [current firmware matrix](versions.md).
## Shared Signal Catalogue
Additional Rules and the designer share capability-based signals, module/channel aliases and profile entities. Only explicitly eligible signals are main-input candidates. Main output selected means selection; Main output active means actual output activity. Do not conflate them when diagnosing.
System inputs include MCU/output/Work/after-run state, individual/all-module JBC Work and Stand, connection/fault state, filter predicates and markers 1-8. Availability depends on module capability and current firmware.
## Additional Rules
Up to 16 simple rules connect an input to an action. They can be configured without selecting a main input. Save and test with genuine state transitions.
Supported targets include module I/O, Continuous mode, extraction levels, main selections, ECO inhibition, display wake/backlight and markers. Output rules re-synchronize the valid state after a target module reconnects.
## Boolean Definitions
| Limit | Value |
| --- | --- |
| stored definitions | 32 |
| blocks per definition, including inputs/outputs | 64 |
| connections per definition | 128 |
| serialized definition | 24000 UTF-8 bytes |
| distinct runtime output targets across active definitions | 32 |
The editor reads limits from the MCU. Oversized graphs are not silently truncated; saving must fail clearly and preserve the stored graph.
1. Choose a slot, name it and assign actual inputs.
2. Connect AND/OR/NOT, Toggle, SR/RS, TON/TOF, edge trigger, pulse or clock blocks as needed.
3. Assign output targets deliberately; check disconnected or missing devices.
4. Test Simulation. Simulated state is not confirmed hardware feedback and must not be interpreted as a physically switched output.
5. Save/enable and inspect actual states and timers in Live mode.
Connect by dragging or supported tap gestures; port snapping highlights the target. Multiple blocks and wires can be selected and moved/edited together. Manual wire segments complement orthogonal routing. Cancelling a reconnection preserves the original wire.
## Evaluate State Correctly
Timer/edge outputs are not equivalent to a maintained HIGH. For R_TRIG -> Toggle/RS, use the correct input and a real LOW-to-HIGH transition; an already-high source does not repeatedly generate edges.
Filter data valid requires current usable data. Global validity means at least one valid filter, not that every filter is healthy. For a healthy individual filter use valid AND NOT change soon AND NOT replace. NOT alone does not make unknown/offline data reliably healthy.
## Shared System Actions
ECO inhibition, backlight and marker requests are OR-combined across producers. Disabling/deleting a producer releases only its own request. These runtime actions do not overwrite saved brightness or ECO settings.
Display wake is an edge action, not repeated waking while HIGH. Markers start LOW after MCU restart. Avoid feedback without appropriate timing.
Continue with [profiles](profiles.md), [Fan/IO](fan-io.md) and [diagnostics](diagnostics.md).
