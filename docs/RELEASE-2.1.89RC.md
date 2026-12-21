> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Open Fume Extractor 2.1.89RC

This stable GitHub release refreshes the community MCU-S3, MCU-P4 PRE-V3 and
MCU-P4 WIFI6-PoE-ETH V3.1+ firmware packages to 2.1.89RC. Community source
snapshots exclude private/local configuration, and the compiled images have
been checked for disabled developer functionality.

## Firmware Selection

| Target | Version | ESP image revision range |
| --- | --- | --- |
| MCU-S3 | 2.1.89RC | ESP32-S3 only |
| MCU-P4 PRE-V3 | 2.1.89RC | full revision 1-199 |
| MCU-P4 WIFI6-PoE-ETH V3.1+ | 2.1.89RC | full revision 301-399 |

Use the signed normal `.bin` for OTA and the complete `*-merged.bin` only for
an initial USB/web-flasher installation at address `0x0`. Select the exact P4
board generation. These files are not interchangeable with display firmware.

The PRE-V3 export originally had unrestricted revision fields. Its application
and bootloader headers were restricted during packaging, using esptool's header
writer and regenerated image digests. All compiled segments and all other
merged-image regions were verified unchanged. This required no new compilation.
The original user exports were preserved. Ed25519 OTA signing was performed
only after this correction.

The source snapshots and firmware exports were validated together before
publication. This is not a new long-term hardware qualification, and does not
claim to fix the separately investigated display watchdog resets.

## Displays and Other Modules

The previously published S3 RGB display 1.4.78RC and P4 RGB display 1.0.35RC
remain available with their tested render defaults. See
[Display Render Profiles](Display-Render-Profiles.md). Other module firmware
catalog entries and packages are retained unchanged by this MCU publication.

See [Firmware Files](FIRMWARE.md) for all downloads and SHA-256 checksums.
