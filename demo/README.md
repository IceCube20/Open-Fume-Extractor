# OFE Browser Demo / Browser-Demo

[Demo öffnen / Open demo](https://icecube20.github.io/Open-Fume-Extractor/demo/) ·
[Deutsches Handbuch](../docs/de/README.md) · [English handbook](../docs/en/README.md)

## Deutsch

Die Demo läuft vollständig im Browser, ohne MCU, Anmeldung, MQTT-Broker oder USB-Gerät.

- Alle sechs MCU-Webseiten nutzen die originalen HTML-/JavaScript-Erzeuger der Firmware. Netzwerk/System, Bus-Diagnose, Updates und USB/SD werden mit einem lokalen C++-Hostprogramm und fiktiven Daten exportiert.
- Die Displayansicht bildet das aktuelle 800×480-LVGL-Layout mit dessen Farbpalette, Montserrat-Schrift, kompakten Modulzeilen, Alarmen und Systemeinstellungen nach. Sie ist keine ESP32-/LVGL-Emulation; Browser-Schriftrasterung und native Auswahllisten unterscheiden sich vom Gerät.
- Web, Display und Nebeneinanderansicht teilen acht fiktive Module und einen Zustand.
- JBC Work, Leistung, Dauerlauf, Nachlauf, Ausgänge, Modulnamen, Verbindungsüberwachung und Lokalisierung lassen sich ausprobieren.
- Szenarien: Filterwarnung, Tachofehler, lokale Trennung, Modul offline, mehr als sechs Alarme und Energiesparen.
- Display: Home, Modulliste, scrollbar vollständige Alarme, Hell/Dunkel, Helligkeit und 0°/180°.
- Der originale Logikeditor bearbeitet/speichert Pläne im Demo-Modell und nutzt seinen bestehenden Browser-Simulator. MCU-Laufzeitkern und echte Routingausführung werden nicht emuliert.
- Die originalen Formulare bedienen ein begrenztes Modell im Tab. Diagnosewerte sind simuliert, keine Messwerte. Echte Netzwerkwechsel, Anmeldung, Firmware-Installation und Koprozessor-Downloads sind gesperrt. Eine separat gekennzeichnete Update-Vorschau simuliert nur den Fortschritt; originale Firmware-Prüfungen werden nicht verändert.
- Virtuelle USB-/SD-Laufwerke unterstützen Text-/JSON-/CSV-/Profildateien bis 1 MiB und maximal 32 Dateien pro Laufwerk. Das ist eine Demo-Schranke, nicht das reale MCU-Dateilimit.
- Bluetooth-Kopplung, Hardwarekalibrierung, GPIO-Übernahme, echte Audiohardware und nicht unterstützte Befehle werden nicht ausgeführt. Unbekannte API-Aufrufe werden abgewiesen, nicht als Erfolg quittiert.

Kennungen und Werte sind erfunden. 192.0.2.1 ist eine Dokumentationsadresse, kein Verbindungsziel.
Daten liegen im Tab-Arbeitsspeicher bis zum Neuladen/Zurücksetzen; UI-Präferenzen können im Browser bleiben. Keine echten Zugangsdaten eingeben.

GitHub-READMEs erlauben keine eingebettete interaktive Anwendung. Der Link öffnet GitHub Pages; Fotos und Videos bleiben ergänzend in der Galerie.

## English

The demo runs entirely in the browser, without an MCU, login, broker or USB device.

- All six MCU pages use the original firmware HTML/JavaScript renderers. Network/System, Bus Diagnostics, Updates and USB/SD are exported using a local C++ host program with fictional data.
- The display recreates the current 800×480 LVGL layout, palette, Montserrat font, compact module rows, alarms and system settings. It is not ESP32/LVGL emulation: browser font rasterization and native select menus differ from the device.
- Web, display and split views share eight fictional modules and one state model.
- Try Work, power, Continuous mode, afterrun, outputs, labels, connection monitoring and location.
- Scenarios cover filter warnings, tachometer faults, local disconnection, offline nodes, more than six alarms and power saving.
- Display pages support Home, Modules, scrollable complete alarms, light/dark, brightness and 0°/180°.
- The original Logic Designer edits/saves drafts in the demo model and uses its existing browser simulator. MCU runtime and actual routing execution are not emulated.
- The original forms operate a limited in-tab model. Diagnostics are simulated, not measured. Actual networking, authentication, firmware installation and coprocessor downloads are disabled. A separately labeled update preview only simulates progress; original firmware validation remains unchanged.
- Virtual drives support text/JSON/CSV/profile files up to 1 MiB and 32 files per drive. This is a demo limit, not the MCU's real limit.
- Bluetooth pairing, hardware calibration, GPIO application, real audio hardware and unsupported commands are not executed. Unknown calls fail rather than silently succeeding.

Values and identities are fictional. 192.0.2.1 is a documentation address, not a connection target.
Data lives in tab memory until reload/reset; UI preferences may remain in storage. Do not enter real credentials.

GitHub READMEs cannot embed an interactive application. The link opens GitHub Pages; photos/videos remain available as supplementary gallery content.

## Build and Tests / Bauen und Prüfen

No ESP toolchain, firmware build, private configuration or signing key is needed.
Generating the static pages requires a C++17 host compiler (GCC/Clang, or Visual
Studio 2022 Community with the Windows SDK). Serving/testing the checked-in demo
does not require a compiler. From the project root:

~~~powershell
python tools/build_demo.py
python tools/build_demo.py --check
node --test tools/tests/test_demo_model.mjs
python tools/serve_demo.py --port 8767
~~~

Open http://127.0.0.1:8767/demo/ using HTTP, not a local file URL.
For the browser regression, install Playwright and its Chromium browser, then run node tools/tests/test_demo_browser.cjs.
Windows uses Edge by default. Override the static demo URL with OFE_DEMO_URL.
Screenshots remain in ignored tools/tests/build-checks/demo-browser.

The generator records public UI source hashes and rejects unreviewed string/macro layouts. Check mode compares generated files against a temporary build. CI and model tests do not require ESP build tools.

## Isolation and Licenses / Trennung und Lizenzen

There is no device-proxy server. Device fetches/XHR/forms use a local mock API. Unknown operations fail; external fetches are blocked and CSP limits connections to the page origin.
The iframe is trusted project code, not a boundary for arbitrary third-party scripts. Tests assert requests remain inside the static demo directory and reject a private-IP fetch explicitly.

Firmware-derived UI and demo code retain GPL-3.0-or-later.
The unchanged libavoid-js 0.4.5 router/WASM is LGPL-2.1-or-later:
[license](assets/LICENSE), [upstream/build notes](assets/README.md), [corresponding project source](../assets/vendor/libavoid/README.md).
Existing icon notices remain in [the public transport icon source](../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/WebTransportIcons.h).
Montserrat Medium 500 is unmodified Fontsource 5.2.6 under the SIL OFL 1.1:
[license](assets/montserrat/LICENSE), [provenance](assets/montserrat/README.md).
