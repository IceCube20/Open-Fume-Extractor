# Fan/IO, Fan/IO Pro and LED Outputs

[Handbook](README.md) | [Deutsch](../de/fan-io.md)

Applies to the [current firmware matrix](versions.md).
## Hardware Editor
Enable/disable the main fan, select Relay, PWM or Relay+PWM and configure GPIOs, polarity, push-pull/open-drain drive, frequency and power bounds. PWM range is 10-30000 Hz. A disabled main fan is not a main-output candidate.
Configure additional inputs/outputs and aliases. Reserved, occupied or unsuitable pins are not free choices. Classic ESP32 GPIO34..39 are input-only without internal pulls: provide external biasing.
Changes are a draft. Validate and explicitly apply, then read the configuration back from the module. Export/import uses browser files, with P4 USB/SD as an additional option. Import alone does not reconfigure hardware. Back up the existing hardware file before migration.
## RPM Monitoring
Set the tach GPIO and pulses per revolution correctly; the default is two pulses. Minimum speed is 0-65535 RPM, default 0. No tach measurement is available without its configured GPIO.
After the 2500 ms startup grace under active demand, zero RPM reports missing feedback `0x0100`; positive RPM below the configured minimum reports `0x0400`. Equality satisfies the threshold. PWM monitoring needs at least 10% effective demand; relay mode uses its enabled state.
Minimum 0 disables only the additional low-speed fault, not missing feedback. These indications are not automatic emergency shutdowns. Test the threshold at the lowest operating fan power too.
## LED Strip
One optional WS2812/SK6812-style strip uses a free output-capable GPIO, not the OFE/EVT status LEDs on GPIO4. Provide suitable external power and signal levels. Connect ground appropriately; do not power LEDs from a GPIO.
Up to 128 pixels and 32 named virtual channels are supported. Set RGB/RGBW model/order, global brightness and each channel's pixel range, color, effect and individual brightness. RGBW can automatically send the common RGB component to white; no separate manual white slider is required.
Current firmware provides twelve effects including solid, blink, breathe, scanner and rainbow. Effects run locally on the module. Higher channel numbers win overlapping active ranges. Routing/logic switches channel state; color/effect belong to hardware configuration.
Test every pixel and range boundary, especially scanner endpoints. A dark strip can indicate wrong model/order, GPIO, signal level or power. Communication loss/OTA resets control states; this is not a safety-rated or guaranteed retained alarm lamp.
## Pro: Filter and Pressure
Modes are Off, Pressure, Runtime or both. Configure the analog or SDP3x sensor, GPIO/I2C and clean/warning/full calibration in the real airflow path. There are no universal sensor-pin assignments for all installations.
Set the runtime interval and reset it after actual filter replacement. Pressure and runtime alarms are independent: healthy pressure does not clear an expired timer, and a timer reset does not clear a pressure fault.
Distinguish incomplete calibration, invalid data and a real filter warning. Combine filter predicates with data-valid in automation.
Continue with [hardware](hardware.md), [automation](automation.md) and [diagnostics](diagnostics.md).
