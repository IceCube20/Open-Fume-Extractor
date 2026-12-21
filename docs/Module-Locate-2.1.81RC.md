> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Modul lokalisieren / Locate a Module

## Bedienung

In der MCU-Modulliste steht neben Neustart ein Zielscheiben-Button. Anklicken
startet die Lokalisierung, erneutes Anklicken beendet sie. Der aktive Button
bleibt blau markiert. Mehrere Module lassen sich gleichzeitig lokalisieren.
Der Button erscheint nur bei Firmware mit Lokalisierungsunterstuetzung;
bei einem offline gemeldeten Modul ist er deaktiviert.

Die EVT-LED wechselt alle 300 ms zwischen Blau und Weiss. Kritische Fehler
und Firmware-Updates haben Vorrang. Die OFE-LED behaelt ihre normale Anzeige.
Globale LED-Abschaltung, Helligkeit und Energiespar-Helligkeitsbegrenzung
bleiben wirksam. Die virtuellen EVT-Anzeigen in Status und Bus-Diagnose
kennen das neue Blinkmuster ebenfalls.

Alle vier Displayvarianten zeigen zusaetzlich ein mittiges Popup mit
blau/weiss blinkendem Rahmen und dem Text "Lokalisierung / Dieses Display
wird gesucht." Die bisherige Ansicht bleibt erhalten und der Touch wird
nicht gesperrt. Die Hintergrundbeleuchtung bleibt waehrenddessen wach.
Der GUI-Task zeichnet das Popup; der Transport uebergibt nur einen kleinen
geschuetzten Zustandswert. Das Popup wird einmalig angelegt und danach
wiederverwendet; beim Blinken werden nur die schmalen Rahmenleisten geaendert.

Die Auswahl wird nicht gespeichert. Bei erkannter Offline-Verbindung wird
sie verworfen; ohne Erneuerung durch die MCU endet sie nach spaetestens
8 Sekunden. Eine neue MCU sendet eine ausgeschaltete Lokalisierungskarte.

## Operation

Use the target icon next to Restart in the MCU module list. Click once to
locate a module, click again to stop. Active buttons stay highlighted.
Multiple modules can be located independently. Unsupported firmware does
not show this button; offline modules cannot start locating.

The EVT LED alternates blue/white every 300 ms. Critical faults and firmware
updates take priority. The OFE LED and global brightness/power-save settings
are unchanged. Status and bus-diagnostics virtual EVT indicators show the
same pattern. Locate state is volatile and expires within 8 seconds without
MCU refresh, including after an MCU replacement.

All four display variants additionally show a centered popup: "Locating /
This display is being located." Its border alternates blue/white; the
underlying view and touch remain available. Automatic backlight sleep is
inhibited while locating. All LVGL operations belong to the GUI task;
the transport only publishes a protected state value. Popup objects are
reused and only the thin border strips change during blinking.

## Protocol and Builds

- MCU: 2.1.81RC; S3, P4 PRE-V3 and P4 PoE share the implementation.
- New capability: `CAP_MODULE_LOCATE`, bit 30.
- New broadcast command: `CMD_LOCATE_SYNC`, 0x15, MCU source only.
- Payload: 0xC8, version 1, 12-byte bitmap for addresses 0x10 through 0x6F.
- Active maps refresh at the existing one-second LED-sync cadence; idle
  operation adds no periodic locate frames. An all-off map ends a session.
- Existing 32-byte LED_SYNC connection-monitor payload remains unchanged.
- WiFi displays receive the broadcast through their existing display link.
- The authenticated POST endpoint `/module/locate` accepts a 16-digit hex
  `uid` and `enabled=0|1`; the MCU command queue resolves the current address.
- Updated module firmware is required: Fan/IO 1.1.84, Fan/IO Pro 1.1.80,
  JBC FAE 1.1.75, JBC USB 1.1.91, Weller 1.1.89, Universal 1.0.85,
  Modbus 1.0.72, QSPI display 1.4.48, RGB display 1.4.64,
  ST7796 display 1.0.58, P4 display 1.0.27. Existing version suffixes apply.

## Verification

`python tools/tests/check_module_locate.py` exercises production scheduler
methods and all eleven receiver branches: independent address bits, UID
resolution, on/off maps, offline cleanup, lease expiry and clock rollover,
critical/update priority, colors and no idle locate traffic.

Source guards and browser tests cover authenticated routes, unsupported/
offline firmware, button state, request failures and DE/EN layouts at
320, 390, 1440 and 1920 pixels. Hardware flashing is a separate step.
