> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Scrollable Display Alarms / Durchscrollbare Display-Alarmliste

## Deutsch

Ab MCU 2.2.1RC und den unten genannten Displayversionen werden alle aktiven
MCU-Alarme einzeln in der Alarmliste angezeigt. Die bisherige Begrenzung auf
sechs beschriebene Eintraege entfaellt. Zum Durchsehen normal vertikal scrollen.
Warnungen bleiben gelb, Fehler rot. Bei unterbrochener MCU-Verbindung erscheint
weiterhin die lokale Meldung zur verlorenen Verbindung.

| Firmware | Alarmliste ab |
| --- | --- |
| MCU-S3 / MCU-P4 PRE-V3 / MCU-P4 PoE | 2.2.1RC |
| QSPI 320x480 | 1.4.60RC |
| ST7796 320x480 | 1.0.70RC |
| S3 RGB 800x480 | 1.4.90RC |
| P4 RGB 800x480 | 1.0.50RC |

Fuer die vollstaendige Liste **MCU und das jeweilige Display aktualisieren**.
Andere Busmodule benoetigen dafuer keine neue Firmware. Die Quellversion ist
nicht mit einem bereits neu kompilierten oder veroeffentlichten Image gleichzusetzen.

## English

MCU 2.2.1RC and the display versions above expose every active MCU alarm in the
vertically scrollable alarm list, rather than only the first six detailed entries.
Both RS485 and WiFi use the same format. Warning/error colors and the local
MCU-disconnected message are retained. Update both the MCU and the display;
other interface modules do not need updating for this feature.

## Implementation and Compatibility

- The existing v1 six-item prefix is unchanged. An optional versioned tail carries
  six additional indexed records and a snapshot signature. Packets remain at most
  85 bytes, within the existing bus limit. Older displays can still consume the
  prefix; older MCUs still work but cannot supply details beyond their first six.
- The MCU computes the signature over the entire alarm set, not just its prefix.
  It advances the per-display cursor only after ACK. Existing asynchronous WiFi
  behavior and per-request pacing remain in place. A ticking Weller disconnect
  age is no longer included in these alarm records because their text does not
  show it; this prevents otherwise identical lists restarting every second.
- A fixed, trivially copyable display cache holds up to 100 records. This covers
  the current maximum of two records per module plus four system records on the
  32-module MCU-P4. Received-page bits keep incomplete, duplicate and reordered
  pages separate from another snapshot. Existing task-owned status exchange
  publishes the cache to the GUI without sharing LVGL objects across tasks.
- Only eight LVGL rows are allocated. They are reused at their logical positions
  while a transparent spacer maintains the full scroll extent. Removing alarms
  clamps the current scroll position and hides unused rows.
- Host tests exercise the production sender, all four receivers and list
  renderers, 32/64 generated alarms, the 100-record boundary, generation changes,
  loss/reordering/duplicates, malformed packets, old-peer prefixes, empty and
  shrinking lists, warning/error colors, both languages and MCU disconnection.
  Native UI tests use LVGL adapters; actual display scrolling still needs a
  hardware check. Full firmware builds and flashing are left to the owner.

Run the targeted host regression with:

```powershell
python tools/tests/check_display_alarm_pages.py
python tools/tests/check_connection_monitor.py
```

## Screensaver Follow-up / Bildschirmschoner

QSPI 1.4.61RC, ST7796 1.0.71RC, S3 RGB 1.4.91RC and P4 RGB 1.0.51RC also
correct the screensaver count: it now uses the MCU total, not the six legacy
detail slots. The remaining-count text and the aggregate critical indication
include alarms beyond slot six. Zero alarms remain alarm-free even if an old
severity bit is still present. MCU firmware remains 2.2.1RC for this correction.

Der Besitzer hat die Uebereinstimmung zwischen Alarmliste und Bildschirmschoner
auf Hardware bestaetigt, auch bei mehr als sechs Alarmen und wenn Meldungen
wieder verschwinden. Native Tests pruefen diese Faelle bei allen vier Displays.
