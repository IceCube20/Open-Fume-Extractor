# Universal RS232 and Modbus Profiles

[Handbook](README.md) | [Deutsch](../de/profiles.md)

Applies to the [current firmware matrix](versions.md).
## Workflow and Limits
Up to 32 profile entities, at most 8192 bytes of profile text; user entity IDs start at 20. System/diagnostic entities are separate.
1. Open the module card and graphical protocol/register editor or expert text.
2. Import a matching profile or construct one from the device specification.
3. Review the draft; test requests and writes in a safe setup first.
4. Explicitly generate/save and transfer it to the module.
5. Read the descriptor back and verify `profile_active=yes` and `descriptor_truncated=0`.
Browser-file import/export works on S3; P4 adds USB/SD. Load `.ofeprofile`, `.txt` and supported editor `.json` files only into their matching editor. Selecting a file never applies it automatically.
## Headers and Entities
Common fields include `profile`, `station`, `baud`, `frame`, `protocol` and `checksum`; Universal may add `line_end`, while Modbus specifies its slave address and polling defaults.
Entities declare type, name, key, `ro/wo/rw` access, units, min/max/step and relevant read/write fields. Types include binary sensor, sensor, number, switch, select and text. Device capability, not just its label, determines valid actions.
| Role | Meaning |
| --- | --- |
| `main_input` | eligible extraction/logic input |
| `main_output_enable` | main output on/off |
| `main_output_power` | main power setting |
| `output_enable` | additional switchable output |
Assign roles only when the physical device actually provides them.
## Universal RS232
Match UART framing and electrical levels to the device. Capture request, response pattern and value encoding. An ASCII example, `entity.1.set=d{value:03}`, formats three digits. Binary fields require complete hex bytes, not half-nibbles.
`poll`, `match`, `set`, scaling, time base/display and optional `repeat_on_ms`/`repeat_off_ms` control behavior. Repeat writes only when required by the device.
## Modbus RTU
Specify slave address, function, zero-based register address, type, scaling and `poll_ms`. A read/write entity may use a distinct `read_func` and write function. Respect the device's documented bounds.
Test with a known slave or simulator. Do not conceal a wrong address/base, parity, CRC or reply length by loosening alarm handling.
## Commanded State and Feedback
For `wo`, a transmitted target is not a confirmed device reply. Reloading must not turn an unknown state into a misleading Off. The profile must establish whether real readback is available.
Local connectivity, repeated reply timeouts, checksum faults and protocol errors are distinct diagnostics. Optional muting neither changes bus settings nor repairs communications.
Example profiles are in [profiles](../../profiles/); detailed original formats are in the [reference index](../REFERENCE-INDEX.md).
