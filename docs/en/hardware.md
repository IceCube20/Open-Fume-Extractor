# Hardware and Pinouts

[Handbook](README.md) | [Deutsch](../de/hardware.md)

Applies to the [current firmware matrix](versions.md). GPIO numbers are not connector positions. All signals use 3.3 V logic; verify power, protection and grounding on the exact board. Never connect RS485 A/B directly to GPIO. Use one MCU per OFE bus segment.

## MCU-S3

| Function | GPIO / connection |
| --- | --- |
| OFE RS485 RX / TX | 17 / 16 |
| OFE/EVT status LEDs | 4 (2 × SK6812 GRBW) |

S3: 16 MiB flash, 8 MiB OPI PSRAM, 16 modules. Native USB and USB-UART are distinct board interfaces. USB/SD file management is currently P4-only.

## MCU-P4: Waveshare PRE-V3 / PoE V3.1+

| Function | GPIO / connection |
| --- | --- |
| OFE RS485 RX / TX | 21 / 20 |
| External OFE/EVT LEDs | 4 (2 × SK6812 GRBW) |
| C6 SDIO CLK / CMD | 18 / 19 |
| C6 SDIO D0 / D1 / D2 / D3 | 14 / 15 / 16 / 17 |
| C6 reset | 54 |
| Ethernet PHY / address | IP101 / 1 |
| Ethernet MDC / MDIO / reset | 31 / 52 / 51 |
| microSD CLK / CMD | 43 / 44 |
| microSD D0 / D1 / D2 / D3 | 39 / 40 / 41 / 42 |
| microSD power | 45 (active Low) |
| ES8311 I2C SDA / SCL | 7 / 8 (0x18) |
| I2S MCLK / BCLK / WS / DOUT | 13 / 12 / 10 / 9 |
| Audio ADC, reserved | 11 |
| Speaker amplifier enable | 53 (active High) |

PRE-V3: 16 MiB flash; PoE profile: 32 MiB flash; both 32 MiB PSRAM and up to 32 modules. Do not interchange firmware profiles. Audio, SD, radio and Ethernet are onboard connections, not spare GPIOs. SDMMC slot 0 is separate from C6 SDIO slot 1. Board configuration reserves GPIO7..19, 28..31, 34..45 and 49..54; PoE additionally reserves GPIO6. A non-reserved pin is not automatically free or accessible. Use only the intended speaker connector.

## Standard ESP32 Modules

| Function | GPIO / connection |
| --- | --- |
| OFE RS485 RX / TX | 26 / 25 |
| OFE/EVT LEDs | 4 |
| Local device bus RX / TX | 17 / 16 |

Applies to JBC FAE Bus, Weller, Fan/IO, Fan/IO Pro, Universal RS232 and Modbus RTU. Local bus: JBC FAE 250000/8E1, Weller 1200/8N1, Universal/Modbus default 9600/8N1 with profile overrides. Actual RS232 requires MAX3232 level conversion; Modbus needs its own RS485 transceiver separate from OFE.

## Fan/IO and Fan/IO Pro: Defaults

| Function | GPIO / connection |
| --- | --- |
| Main output enable | 18 (active High) |
| Fan PWM | 19 |
| Fan tachometer | 21 (2 pulses/revolution) |
| IN1 / IN2 | 32 / 33 |
| OUT1 / OUT2 | 22 / 23 |

Stored hardware profiles override defaults. PWM defaults to 1000 Hz, adjustable 10..30000 Hz. GPIO34..39 are input-only without internal pull resistors. LED strips need a free output-capable GPIO, not GPIO4 or an occupied bus/fan pin. Pro pressure-sensor pins are assigned in the editor. This table does not specify the power stage, protection or permissible load currents.

## JBC USB: ESP32-S3

| Function | GPIO / connection |
| --- | --- |
| OFE RS485 RX / TX | 17 / 16 |
| OFE/EVT LEDs | 4 |
| Native USB D− / D+ | 19 / 20 |
| USB VBUS | 5 V (protected/current-limited) |

USB host for the station's CP210x adapter. Its station UART runs at 500000 baud, 8E1. USB data is not RS485 or 5 V TTL.

## Display QSPI 320×480

| Function | GPIO / connection |
| --- | --- |
| OFE RS485 RX / TX | 18 / 17 |
| Status LED / backlight | 46 / 1 |
| Touch SDA / SCL / RST / INT | 4 / 8 / 12 / 11 |
| Panel CS / SCK / MOSI / MISO | 45 / 47 / 21 / 48 |
| Panel WP / HD | 40 / 39 |

JC3248W535C_I_Y with AXS15231B and QSPI. Do not substitute the ST7796 SPI profile.

## Display S3 RGB 800×480

| Function | GPIO / connection |
| --- | --- |
| OFE RS485 RX / TX | 18 / 17 |
| Backlight | 2 |
| Touch SDA / SCL / RST | 19 / 20 / 38 |
| DE / VSYNC / HSYNC / PCLK | 40 / 41 / 39 / 42 |
| Red R0..R4 | 45, 48, 47, 21, 14 |
| Green G0..G5 | 5, 6, 7, 15, 16, 4 |
| Blue B0..B4 | 8, 3, 46, 9, 1 |

Guition JC8048W550 with RGB565/GT911. GPIO4 and GPIO46 carry panel data, not spare status LEDs. Tested PSRAM clock is 80 MHz; this pinout does not approve overclocking.

## Display ST7796 320×480

| Function | GPIO / connection |
| --- | --- |
| OFE RS485 RX / TX | 7 / 15 |
| Optional status LED | 46 (default disabled) |
| Backlight | 9 |
| Panel SCK / MOSI / CS / DC / RESET | 10 / 11 / 12 / 13 / 14 |
| Touch SDA / SCL / INT / RESET | 18 / 3 / 17 / 8 |

ST7796 SPI panel with FT63x6. GPIO16 is wired to SD-CS and remains unused.

## Display P4 RGB 800×480

| Function | GPIO / connection |
| --- | --- |
| OFE RS485 UART RX / TX | 48 / 47 |
| I2C SDA / SCL | 45 / 46 |
| Touch RESET / INT | 36 / 42 |
| DE / VSYNC / HSYNC / PCLK | 2 / 41 / 40 / 3 |
| RGB D0..D15 (driver order) | 8, 7, 6, 5, 4, 14, 13, 12, 11, 10, 9, 19, 18, 17, 16, 15 |
| Backlight | STC8 I2C 0x2F |
| C6 SDIO CLK / CMD | 53 / 54 |
| C6 SDIO D0 / D1 / D2 / D3 | 52 / 51 / 50 / 49 |
| C6 reset | 20 |
| Physical status LED | OFE_STATUS_LED_PIN = -1 |

ELECROW CrowPanel Advanced 5-inch V1.0, ST7262/GT911, PRE-V3 P4 profile. Its UART connector is not an RS485 transceiver. C6 pins differ from Waveshare MCUs. No direct backlight PWM or default external status LED. Do not repurpose RGB/radio/touch pins.

## Bus Wiring

[OFE and local interfaces](bus.md) covers topology, termination and separate buses. Auto-DE/RE is the standard configuration; transceiver limits and safe power still need to match the actual hardware. These tables replace neither schematics nor load/safety validation.
