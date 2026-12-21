# Hardware und Pinbelegung

[Handbuch](README.md) | [English](../en/hardware.md)

Gilt für die [aktuelle Firmwarematrix](versions.md). GPIO-Nummern sind keine Steckerpositionen. Alle Signale sind 3,3-V-Logik; Versorgung, Schutz und Masseführung anhand der konkreten Platine prüfen. RS485 A/B niemals direkt an GPIO anschließen. Nur eine MCU pro OFE-Bussegment.

## MCU-S3

| Funktion | GPIO / Anschluss |
| --- | --- |
| OFE RS485 RX / TX | 17 / 16 |
| OFE-/EVT-Status-LEDs | 4 (2 × SK6812 GRBW) |

S3: 16 MiB Flash, 8 MiB OPI-PSRAM, 16 Module. Native USB und USB-UART sind unterschiedliche Boardanschlüsse. USB-/SD-Dateiverwaltung ist derzeit P4 vorbehalten.

## MCU-P4: Waveshare PRE-V3 / PoE V3.1+

| Funktion | GPIO / Anschluss |
| --- | --- |
| OFE RS485 RX / TX | 21 / 20 |
| Externe OFE-/EVT-LEDs | 4 (2 × SK6812 GRBW) |
| C6 SDIO CLK / CMD | 18 / 19 |
| C6 SDIO D0 / D1 / D2 / D3 | 14 / 15 / 16 / 17 |
| C6 Reset | 54 |
| Ethernet PHY / Adresse | IP101 / 1 |
| Ethernet MDC / MDIO / Reset | 31 / 52 / 51 |
| microSD CLK / CMD | 43 / 44 |
| microSD D0 / D1 / D2 / D3 | 39 / 40 / 41 / 42 |
| microSD Versorgung | 45 (active Low) |
| ES8311 I2C SDA / SCL | 7 / 8 (0x18) |
| I2S MCLK / BCLK / WS / DOUT | 13 / 12 / 10 / 9 |
| Audio ADC, reserviert | 11 |
| Lautsprecherverstärker aktivieren | 53 (active High) |

PRE-V3: 16 MiB Flash; PoE-Profil: 32 MiB Flash; beide 32 MiB PSRAM und bis 32 Module. Nicht die Firmwareprofile vertauschen. Audio, SD, Funk und Ethernet sind interne Boardverbindungen, keine freien GPIOs. SDMMC Slot 0 ist vom C6-SDIO Slot 1 getrennt. Die Boardkonfiguration reserviert GPIO7..19, 28..31, 34..45 und 49..54; beim PoE zusätzlich GPIO6. Ein nicht gesperrter Pin ist nicht automatisch frei oder herausgeführt. Lautsprecher nur am vorgesehenen Anschluss betreiben.

## ESP32-Standardmodule

| Funktion | GPIO / Anschluss |
| --- | --- |
| OFE RS485 RX / TX | 26 / 25 |
| OFE-/EVT-LEDs | 4 |
| Lokaler Gerätebus RX / TX | 17 / 16 |

Gilt für JBC FAE Bus, Weller, Fan/IO, Fan/IO Pro, Universal RS232 und Modbus RTU. Lokaler Bus: JBC FAE 250000/8E1, Weller 1200/8N1, Universal/Modbus standardmäßig 9600/8N1 und profilabhängig. Echte RS232 benötigt MAX3232-Pegelwandlung; Modbus benötigt einen eigenen RS485-Transceiver, getrennt vom OFE-Bus.

## Fan/IO und Fan/IO Pro: Werkseinstellungen

| Funktion | GPIO / Anschluss |
| --- | --- |
| Hauptausgang Enable | 18 (active High) |
| Lüfter PWM | 19 |
| Lüfter Tacho | 21 (2 pulses/revolution) |
| IN1 / IN2 | 32 / 33 |
| OUT1 / OUT2 | 22 / 23 |

Gespeicherte Hardwareprofile ersetzen Werkseinstellungen. PWM standardmäßig 1000 Hz, einstellbar 10..30000 Hz. GPIO34..39 sind nur Eingänge ohne interne Pull-Widerstände. LED-Strang auf einen freien ausgangsfähigen GPIO legen, nicht GPIO4 oder bereits belegte Bus-/Lüfterpins. Drucksensorpins beim Pro werden erst im Editor zugeordnet. Laststufe, Schutz und zulässige Ströme sind nicht allein durch diese Tabelle definiert.

## JBC USB: ESP32-S3

| Funktion | GPIO / Anschluss |
| --- | --- |
| OFE RS485 RX / TX | 17 / 16 |
| OFE-/EVT-LEDs | 4 |
| Native USB D− / D+ | 19 / 20 |
| USB VBUS | 5 V (protected/current-limited) |

USB-Host für den CP210x-Adapter der Station. Dahinter läuft die Stations-UART mit 500000 Baud, 8E1. USB-Daten nicht mit RS485 oder 5-V-TTL verwechseln.

## Display QSPI 320×480

| Funktion | GPIO / Anschluss |
| --- | --- |
| OFE RS485 RX / TX | 18 / 17 |
| Status-LED / Hintergrundbeleuchtung | 46 / 1 |
| Touch SDA / SCL / RST / INT | 4 / 8 / 12 / 11 |
| Panel CS / SCK / MOSI / MISO | 45 / 47 / 21 / 48 |
| Panel WP / HD | 40 / 39 |

JC3248W535C_I_Y mit AXS15231B und QSPI. Nicht mit dem ST7796-SPI-Profil vertauschen.

## Display S3 RGB 800×480

| Funktion | GPIO / Anschluss |
| --- | --- |
| OFE RS485 RX / TX | 18 / 17 |
| Hintergrundbeleuchtung | 2 |
| Touch SDA / SCL / RST | 19 / 20 / 38 |
| DE / VSYNC / HSYNC / PCLK | 40 / 41 / 39 / 42 |
| Rot R0..R4 | 45, 48, 47, 21, 14 |
| Grün G0..G5 | 5, 6, 7, 15, 16, 4 |
| Blau B0..B4 | 8, 3, 46, 9, 1 |

Guition JC8048W550 mit RGB565/GT911. GPIO4 und GPIO46 sind Paneldaten, keine freien Status-LED-Pins. Getestete PSRAM-Taktrate ist 80 MHz; das Pinout ist keine Freigabe für Übertaktung.

## Display ST7796 320×480

| Funktion | GPIO / Anschluss |
| --- | --- |
| OFE RS485 RX / TX | 7 / 15 |
| Optionale Status-LED | 46 (default disabled) |
| Hintergrundbeleuchtung | 9 |
| Panel SCK / MOSI / CS / DC / RESET | 10 / 11 / 12 / 13 / 14 |
| Touch SDA / SCL / INT / RESET | 18 / 3 / 17 / 8 |

ST7796-SPI-Panel mit FT63x6. GPIO16 ist mit SD-CS verbunden und bleibt ungenutzt.

## Display P4 RGB 800×480

| Funktion | GPIO / Anschluss |
| --- | --- |
| OFE RS485 UART RX / TX | 48 / 47 |
| I2C SDA / SCL | 45 / 46 |
| Touch RESET / INT | 36 / 42 |
| DE / VSYNC / HSYNC / PCLK | 2 / 41 / 40 / 3 |
| RGB D0..D15 (Treiberreihenfolge) | 8, 7, 6, 5, 4, 14, 13, 12, 11, 10, 9, 19, 18, 17, 16, 15 |
| Hintergrundbeleuchtung | STC8 I2C 0x2F |
| C6 SDIO CLK / CMD | 53 / 54 |
| C6 SDIO D0 / D1 / D2 / D3 | 52 / 51 / 50 / 49 |
| C6 Reset | 20 |
| Physische Status-LED | OFE_STATUS_LED_PIN = -1 |

ELECROW CrowPanel Advanced 5 Zoll V1.0, ST7262/GT911, PRE-V3-P4-Profil. Der UART-Stecker enthält keinen RS485-Wandler. C6-Pins unterscheiden sich von den Waveshare-MCUs. Keine direkte Backlight-PWM und standardmäßig keine externe Status-LED. RGB-/Funk-/Touch-Pins nicht anderweitig verwenden.

## Busverdrahtung

[OFE-Bus und lokale Schnittstellen](bus.md) beschreibt Leitungsführung, Terminierung und Trennung der Busse. Auto-DE/RE ist die Standardausführung; Transceivergrenzen und sichere Versorgung müssen dennoch zur realen Hardware passen. Diese Tabellen ersetzen weder Schaltplan noch Last-/Sicherheitsprüfung.
