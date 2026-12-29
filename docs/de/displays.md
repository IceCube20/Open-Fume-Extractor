# Displays und vollständige Alarmliste

[Handbuch](README.md) | [English](../en/displays.md)

Gilt für die [aktuelle Firmwarematrix](versions.md).
## Vier getrennte Ziele
| Display | Anschluss / Besonderheit |
| --- | --- |
| JC3248W535C_I_Y 320x480 | AXS15231B QSPI |
| ST7796 320x480 | SPI, FT63x6 Touch |
| Guition JC8048W550 800x480 | S3 RGB, eigenes High-Performance-SDK |
| ELECROW CrowPanel Advanced 5 Zoll 800x480 | P4 PRE-V3, RGB/ST7262 und GT911 |
Images nicht austauschen. Das P4-Display ist weder eine Waveshare-MCU noch ein beliebiges P4-Board. Aktuelle Versionen: [Matrix](versions.md).
## RS485, WLAN und Bluetooth
Bei Automatik arbeitet das Display bevorzugt über verfügbares RS485 und kann bei Ausfall auf gespeicherte authentifizierte WLAN-Kopplung wechseln. Das Symbol zeigt die aktive Verbindung. WLAN-Bögen zeigen Empfangsstärke; nicht aktive Bögen bleiben grau sichtbar.
Mit Kabel: MCU-Displaykopplung für die richtige Seriennummer öffnen, am Display System > Verbindung wählen, Netzwerkdaten übernehmen und Kopplungscode eintragen. Danach den Funkweg separat testen.
Ohne Kabel: Am Display Bluetooth-Kopplung starten, in der MCU Displays suchen, Seriennummer wählen und sechsstelligen Vergleichscode auf beiden Seiten bestätigen. Bluetooth dient der Einrichtung, nicht dem laufenden Statusverkehr.
SSID, Passwort, MCU-Adresse und Kopplungscode können manuell eingegeben werden. Kopplung nur bewusst löschen; das ist keine normale Fehlerquittierung.
## Home, Module und Alarme
JBC-Zusammenfassung zuerst, dann die Kachel des gewählten Hauptausgangs, danach die übrigen unterstützten Module. Farben unterscheiden Warnung, Fehler und Update. OFE-online und lokale Geräteverbindung sind getrennte Zustände.
Alle vier Displays zeigen mit MCU 2.2.1RC und den aktuellen Displayversionen sämtliche aktiven MCU-Alarme einzeln in einer vertikal durchscrollbaren Liste. Acht wiederverwendbare Zeilen bilden eine vollständige Liste ab; die Anzeige ist nicht mehr auf sechs Details begrenzt.
Der Bildschirmschoner verwendet dieselbe Gesamtzahl. `+N weitere` zählt alle übrigen Alarme, auch bevor sämtliche Detailseiten angekommen sind. Kritische Alarme hinter Eintrag sechs bleiben rot erkennbar. Verschwundene Meldungen reduzieren Anzahl und Scrollbereich.
Für diese Funktion MCU und Display aktualisieren. Alte MCUs liefern weiterhin nur sechs Details; neue Displays können fehlende Daten nicht selbst erzeugen.
## Drehen und Beleuchtung
0° oder 180° im Display-Systemmenü, in der MCU-Modulkarte oder über unterstützte MQTT-/HA-Entitäten wählen. Die Ausrichtung wird gespeichert und ohne normalen Neustart mit kurzer Bildunterbrechung gewechselt.
Normale Helligkeit und Screensaver-Dimmung sind getrennt. Automatisches Backlight-Aus: Aus, nur im Energiesparen oder immer; Wartezeit 1 bis 60 Minuten. Bei ausgeschalteter Beleuchtung weckt die erste Berührung nur das Licht; nach Loslassen erneut berühren, um keine verdeckte Taste auszulösen.
## Updates und Lokalisierung
Eigene Updates zeigen den tatsächlich genutzten Weg WLAN oder RS485 und schließen nötigenfalls den Verbindungsdialog. Andere Modulupdates werden ebenfalls angezeigt. Abbruch-/Endzustände verlassen die exklusive Updateanzeige wieder.
Lokalisieren über die MCU zeigt auf unterstützter Firmware einen blinkenden Dialog und hält die Beleuchtung wach. Es verändert keine Kopplung.
## Rendering und Diagnose
Ab QSPI 1.4.63RC, ST7796 1.0.73RC, S3 RGB 1.4.93RC und P4 RGB 1.0.54RC wird die Lüfterrotation alle 16 statt 33 ms abgetastet. Symbol, Drehgeschwindigkeit und Renderprofile bleiben unverändert. Der gemeinsame LVGL-Animationstimer arbeitet damit feiner; die tatsächlich sichtbare Bildrate bleibt von Renderlast und Übertragung abhängig.

Mit MCU 2.2.5RC steht im Web-Reiter **CLI** nach Auswahl des Displays derselbe Befehlsparser wie am lokalen seriellen Anschluss zur Verfügung. `help` listet die für das jeweilige Display tatsächlich vorhandenen Befehle auf, beispielsweise `perf`, `render`, `tile`, `ppa`, `refresh`, `timerdiag` oder `qspi`. Nicht jeder Displaytyp bietet jeden Befehl. Die Übertragung nutzt den aktiven OFE-Verbindungsweg, also auch eine gekoppelte WLAN-Verbindung.

Befehle laufen außerhalb des Bus-Tasks. Antworten bis knapp 8 KiB werden seitenweise übertragen; Updates sperren die Ausführung. Render-/Tile-Befehle mit Neustart liefern zuerst ihre Rückmeldung. Nach vollständigem Abholen folgt der Neustart; bei abgebrochener Abfrage greift nach zehn Sekunden das Antwort-Zeitlimit. Abbrechen im Browser macht bereits ausgeführte Änderungen nicht rückgängig. Längere Hardwaretests können wie an der lokalen CLI die Anzeige vorübergehend anhalten. Automatische PERF-Zeilen bleiben lokale serielle Logs und sind kein Web-Livestream.

Freigegebene Profile beibehalten: S3 RGB mit 80-MHz-PSRAM/Flash-SDK, 16-MHz-PCLK und gedrehter synchronisierter Darstellung; P4 RGB mit 24-MHz-PCLK, schnellem 0°-Pfad und FULL-Drehpfad bei 180°. Kein automatisches Boot-Resync als vermeintliche Reparatur einschalten.
Gemessene Benchmarks sind keine garantierten Bildraten: etwa 18-20 FPS auf S3 RGB, etwa 50 FPS bei P4 0° und 28-30 FPS bei 180° im OFE-Test. Eine ruhende Oberfläche kann korrekt 0 FPS melden.
`perf` fragt einmal ab; `perf auto on|off|status` steuert die standardmäßig ausgeschaltete automatische Ausgabe, nur bis zum Neustart. Auf RGB sind `busdiag` und `busdiag reset` für gezielte Messungen verfügbar. `rgbresync` und Render-/Taktversuche sind Diagnosewerkzeuge, keine normalen Bedien- oder Tuningempfehlungen.
S3 RGB 1.4.97RC verkleinert die SRAM-Kachel bei Bedarf innerhalb der bestehenden Speicherreserven, statt den Hybridmodus allein wegen einer nicht verfügbaren Wunschgröße zu verwerfen. `render` zeigt Wunsch und tatsächliche Zeilenzahl getrennt; etwa 40 angefordert und 36 verwendet ist gültig. Echter Speichermangel führt weiterhin zum sicheren Rückfall. [Details](../S3-Hybrid-Tile-1.4.97RC.md).

Weiter: [Build](building.md), [Diagnose](diagnostics.md), [Updates](updates.md).
