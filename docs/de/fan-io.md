# Fan/IO, Fan/IO Pro und LED-Ausgänge

[Handbuch](README.md) | [English](../en/fan-io.md)

Gilt für die [aktuelle Firmwarematrix](versions.md).
## Hardware-Editor
Hauptlüfter ein-/ausschalten, Relais, PWM oder Relais+PWM wählen und GPIOs, Polarität, Push-Pull/Open-Drain, Frequenz und Leistungsgrenzen einstellen. PWM-Bereich: 10 bis 30000 Hz. Deaktivierter Hauptlüfter ist kein Hauptausgangskandidat.
Zusätzliche Eingänge/Ausgänge und Aliase konfigurieren. Reservierte, belegte und ungeeignete Pins sind nicht frei verfügbar. GPIO34..39 des klassischen ESP32 sind nur Eingänge ohne interne Pull-Widerstände: externe Beschaltung vorsehen.
Änderungen sind ein Entwurf. Erst validieren und ausdrücklich übernehmen, danach aus dem Modul zurücklesen. Export/Import über Browser; auf P4 zusätzlich USB/SD. Import allein schaltet keine Hardware um. Vor Migration vorhandene Hardwaredatei sichern.
## Drehzahlüberwachung
Tacho-GPIO und Impulse pro Umdrehung korrekt einstellen; Standard sind zwei Impulse. Mindestdrehzahl in RPM: 0 bis 65535, Standard 0. Ohne Tacho-Pin keine entsprechende Messung.
Bei laufender Anforderung gilt nach 2500 ms Anlaufzeit: 0 RPM meldet fehlende Rückmeldung `0x0100`; eine positive Drehzahl unter eingestelltem Minimum meldet `0x0400`. Gleichheit mit dem Minimum genügt. PWM-Prüfung benötigt mindestens 10 % effektive Anforderung; Relaisbetrieb verwendet den eingeschalteten Zustand.
Minimum 0 schaltet nur die zusätzliche Unterdrehzahlmeldung ab, nicht den fehlenden Tacho. Die Meldungen sind keine automatische Notabschaltung. Grenze auch bei kleinster genutzter Lüfterleistung testen.
## LED-Streifen
Ein optionaler WS2812-/SK6812-artiger Streifen nutzt einen freien ausgangsfähigen GPIO, nicht die OFE-/EVT-Status-LEDs auf GPIO4. Externe geeignete Versorgung und Datenpegel verwenden. GND passend verbinden; LEDs nicht aus einem GPIO versorgen.
Bis zu 128 Pixel und 32 benannte virtuelle Kanäle. RGB/RGBW-Modell und Reihenfolge, Gesamt-Helligkeit und je Kanal Pixelbereich, Farbe, Effekt und eigene Helligkeit konfigurieren. RGBW kann den gemeinsamen RGB-Anteil automatisch als Weiß nutzen; kein zusätzlicher manueller Weißregler nötig.
Aktuelle Firmware bietet zwölf Effekte, darunter Dauerlicht, Blinken, Atmen, Scanner und Regenbogen. Effekte laufen lokal auf dem Modul. Bei überlappenden aktiven Bereichen hat die höhere Kanalnummer Vorrang. In Routing/Logik wird der Kanalzustand geschaltet; Farbe/Effekt sind Hardwarekonfiguration.
Kanalgrenzen mit allen Pixeln testen, besonders Scanner-Endpunkte. Ein stiller Streifen kann durch falsches Modell, Farbreihenfolge, GPIO, Pegel oder Versorgung entstehen. Kommunikationsverlust/OTA setzt Steuerzustände zurück; dies ist keine sicherheitsgerichtete oder garantiert gehaltene Alarmleuchte.
## Pro: Filter und Druck
Modi: Aus, Drucksensor, Laufzeit oder beides. Analogen Sensor bzw. SDP3x, passende Pins/I2C und Kalibrierpunkte für sauber, Warnung und voll am realen Luftweg einrichten. Keine Sensorpins sind pauschal für jede Installation festgelegt.
Laufzeitintervall einstellen und nach tatsächlichem Filterwechsel zurücksetzen. Druck- und Laufzeitalarme werden unabhängig ausgewertet: ein gesunder Druckwert hebt einen abgelaufenen Timer nicht auf. Umgekehrt beseitigt ein Timerreset keinen Druckfehler.
Unvollständige Kalibrierung, ungültige Daten und reale Filterwarnung unterscheiden. Filterauswertung in Logik mit Daten-gültig verknüpfen.
Weiter: [Hardware](hardware.md), [Automatisierung](automation.md), [Diagnose](diagnostics.md).
