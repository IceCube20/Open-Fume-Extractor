> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Open Fume Extractor 2.2.0RC

Stable GitHub release with refreshed community MCU-S3, MCU-P4 PRE-V3 and
MCU-P4 PoE firmware. Private configuration and Developer builds are not published.

## Important: MCU-S3 Partition Migration

The MCU-S3 complete image now uses **two 5 MiB OTA slots**. When moving from
the older layout used by 2.1.97RC and earlier, **back up configuration and local
files, perform a full-flash erase and USB installation, then restore backups**.
NVS and LittleFS move to new addresses. An ordinary app OTA does not install
the new table, even if the application version changes.

Only devices that already have the new table installed can skip this migration.
Firmware version alone does not prove which table is installed. P4 layouts and
all display/interface-module layouts are unchanged. See the
[German/English migration guide](MCU-S3-5MiB-OTA-2.1.98RC.md) before updating.

## Firmware

| Target | Version |
| --- | --- |
| MCU-S3 / MCU-P4 PRE-V3 / MCU-P4 PoE V3.1+ | 2.2.0RC |
| JBC FAE Bus | 1.1.77RC |
| JBC USB | 1.1.93RC |
| Fan/IO | 1.1.87RC |
| Fan/IO Pro | 1.1.83RC |
| Weller Zero Smog | 1.1.91RC |
| Universal RS232 | 1.0.87beta |
| Modbus RTU | 1.0.74beta |
| S3 RGB 800x480 display | 1.4.89RC |
| P4 RGB 800x480 display | 1.0.49RC |
| QSPI 320x480 display | 1.4.59RC |
| ST7796 320x480 display | 1.0.69RC |

The eleven module/display exports remain current and unchanged from 2.1.97RC.
Universal/Modbus keep their existing beta suffixes; the GitHub release is stable.
The bundled Home Assistant integration 0.1.34rc1 is unchanged, not a new HA release.
See [downloads and checksums](FIRMWARE.md).

## Deutsch

- **MCU-S3:** Beide OTA-Slots auf je 5 MiB vergrößert. Es bleiben 5,625 MiB
  LittleFS, 256 KiB NVS und 64 KiB Coredump. Build-Grenzen und Prüfungen sind
  angepasst. Für das neue Layout ist die oben beschriebene einmalige
  **USB-Migration mit vollständigem Löschen und vorheriger Sicherung** nötig.
  Ein App-OTA allein vergrößert die installierten Slots nicht.
- **iPhone-Einrichtung:** Nach dem ersten Passwortwechsel führt eine kurzlebige
  Setup-Sitzung direkt zur Netzwerkseite. Fehlt sie oder läuft sie ab, erscheint
  ein normales Anmeldeformular statt des nativen HTTP-Basic-Dialogs. Der Besitzer
  hat den Ablauf im echten iPhone-WLAN-Anmeldefenster bestätigt.
- Die Setup-Sitzung gilt nur für Konfigurationsrouten im aktiven Setup-Modus.
  Normale LAN-/HA-/OTA-Anmeldung, Origin- und CSRF-Prüfungen bleiben erhalten.
  Cookie: zehn Minuten, HttpOnly, SameSite=Strict, Pfad `/config`, bei HTTPS Secure.
- **MCU-System:** Die Zeile mit Core-0-/Core-1-Auslastung hat 8 px Abstand unter
  dem CPU-Balken. Auf Handy und Laptop sowie im hellen/dunklen Modus geprüft;
  der Besitzer hat den Abstand auf beiden Geräteklassen bestätigt.
- Nach 2.1.99RC folgt entsprechend der Projektzählung 2.2.0RC.

## English

- MCU-S3 gains two 5 MiB OTA slots with 5.625 MiB LittleFS, unchanged 256 KiB NVS
  and 64 KiB coredump sizes. NVS/LittleFS addresses change: migration requires
  backup, full-flash erase and USB installation, not an ordinary app OTA.
- Captive setup continues after the first password change with a ten-minute
  RAM-only session and HTTP 303 redirect. Missing/expired sessions use an HTML
  login form. The owner confirmed the flow in an actual iPhone captive window.
- The setup session does not authenticate normal LAN/HA/API/OTA routes.
  Existing credentials, CSRF/origin checks and HTTPS secure-cookie handling remain.
- CPU core-load text has 8 px clearance beneath its bar, checked in both themes
  and on desktop/mobile, with owner confirmation on phone and laptop.
- Release validation compares the actual merged MCU partition table to the source
  CSV and verifies that the application fits both OTA slots before packaging.

## Validation and Installation

The owner confirmed the S3 USB migration, iPhone password-to-network transition
and CPU spacing on hardware. Host tests cover actual setup handlers, failed
password persistence, cookie expiry/client/credential invalidation, CSRF/origin,
normal-auth isolation, both HTTP/HTTPS configurations and desktop/mobile UI.
Partition checks cover fit, alignment, checksum, actual merged/source identity
and rejection of an old S3 table. These targeted checks are not long-term
qualification of every possible board or browser.

Use the signed normal `.bin` for routine OTA after any required migration.
Use `*-merged.bin` only for full USB/web-flasher installation at address `0x0`.
Select the exact MCU generation. P4 PRE-V3 application/bootloader revision bounds
remain 1-199; P4 PoE bounds remain 301-399. HTTPS remains disabled by default.
