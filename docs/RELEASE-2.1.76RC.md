> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Open Fume Extractor 2.1.76RC

Regular GitHub release, not a prerelease. RC/beta firmware version labels are
retained. Public MCU images are community builds without private configuration
or developer functionality. This release consolidates changes since 2.1.52RC.

## Deutsch

- Alle drei MCU-Varianten erhalten 2.1.76RC. S3, P4 PRE-V3 und P4 PoE bleiben
  getrennte Images mit Chip-, Revisions- und Flashlayout-Pruefung.
- Die neue seriennummernbasierte RS485-Suche bestaetigt gefundene UIDs und teilt
  kollidierende Antwortgruppen auf. Bekannte Module bleiben einzeln abfragbar;
  alte Firmware hat begrenzte Rueckfallwege. Keine Garantie gegen elektrische
  Stoerungen oder identische UIDs. MCU und verkabelte Module aktualisieren.
- Modulbezogene Diagnosezaehler beginnen nach ausdruecklichem Entfernen und
  erneuter Erkennung neu. Globale CRC-/LEN-/ESC-Zaehler behalten ihre Historie.
  Erwartete OTA-Neustarts erzeugen keine kuenstlichen normalen Timeouts mehr.
- Hintergrundscans fehlender Adressen beenden den Energiesparmodus nicht mehr.
  Echte Aktivitaet und ausdrueckliche Wartungsvorgaenge wecken weiterhin auf.
- MQTT-TLS-Zugriffe bleiben im besitzenden Task; Webabfragen verwenden einen
  Status-Snapshot. Zusaetzliche Stack-/Heap-/Resetdiagnose und begrenzte
  LEN-Fehlermitschnitte helfen bei der Eingrenzung verbleibender Fehler.
- Display-Datenaustausch, lokale UART-Uebertragungen und kritische Modulpfade
  sind gegen konkurrierende Zugriffe und fehlerhafte Eingaben gehaertet.
- Fan/IO-LED-Ausgaenge erhalten Effekte und individuelle Helligkeit. Hardware-
  einstellungen lassen sich ueber Browserdateien oder P4-Speichermedien sichern.
- P4-Dateiverwaltung unterstuetzt USB und SD als getrennte Laufwerke, gebuendelte
  Uebertragung und Geschwindigkeitsanzeige. Abgebrochene Transfers und Updates
  koennen freigegeben werden. Geschwindigkeiten bleiben medien-/netzabhaengig.
- HTTPS ist weiterhin ein optionaler Buildpfad und in den oeffentlichen MCU-
  Images standardmaessig aus. MQTT TLS bleibt unabhaengig einstellbar.
- HA 0.1.32rc3 ergaenzt HTTPS-Zertifikat-Pinning und die ausdrueckliche Rueckkehr
  zu HTTP, ohne Geraeteidentitaeten oder vorhandene Dashboards zu ersetzen.

## English

The release includes MCU 2.1.76RC and the current signed OTA/merged images for all
eleven module/display targets. See the [version matrix](Firmwarestaende.md) and
[firmware downloads/checksums](FIRMWARE.md).

- Bounded UID-prefix discovery replaces periodic reply-slot collisions for
  updated wired modules. Exact-UID acknowledgements, fixed search storage and
  gaps for normal polling preserve responsiveness. Legacy devices retain
  fallback discovery. See [protocol and limitations](UID-Discovery-2.1.74RC.md).
- Per-module diagnostics now follow inventory lifetime; planned OTA restart
  recovery does not invent normal timeouts. Background missing-address scans no
  longer wake Eco. See [diagnostics and Eco](MCU-Diagnostics-Eco-2.1.76RC.md).
- MQTT TLS ownership, stack/heap diagnostics, bounded malformed-length capture,
  display task handoffs and local bus error handling improve fault isolation
  without relaxing CRC checks or hiding real transport errors.
- Updated Fan/IO LED controls, hardware configuration import/export and P4 USB/SD
  workflows include per-output brightness, transfer progress/rate and recovery
  from cancelled operations. Actual throughput depends on the medium and link.
- HTTP remains the default. Optional HTTPS requires a deliberately configured
  build and client trust; it is not enabled by installing the HA update.
- The native HA 0.1.32rc3 package supports SHA-256 certificate pinning and an
  explicit `http://` reconfiguration that clears a retained TLS pin. It never
  silently downgrades HTTPS after an error. Existing entity/device identities,
  polling preferences and dashboards are preserved.
- C6 approvals remain board/SDK-specific. The tested PoE silicon 3.2 combination
  can use C6 2.13.1 with the MCU Hosted 2.12.13 driver; other profiles retain
  their existing approvals. Discovery of upstream images never auto-flashes or
  approves them. See [C6 catalog](Hosted-C6-Catalog.md).

## Installation and Validation

Use the exact target's signed application `.bin` for OTA and its `*-merged.bin`
only for initial USB flashing at `0x0`. Never interchange MCU boards or display
variants. Back up configuration first. New UID discovery needs both MCU and wired
module updates; WiFi-only displays do not participate in physical discovery.

Firmware source regression checks: 481 tests, one intentionally skipped. Native
tests additionally cover real parser/discovery, diagnostic lifecycle and Eco
methods. Reported PoE operation shows no recurring CRC/LEN errors in the observed
window; rare WiFi display timeouts remain separate. This is not a claim that
every board combination has completed a long-duration hardware qualification.

Start at the [documentation index](README.md).
