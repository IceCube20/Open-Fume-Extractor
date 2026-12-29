# Open Fume Extractor: Deutsches Handbuch

[English](../en/README.md) | [Dokumentationsauswahl](../README.md) | [Projektgalerie](../PROJECT-GALLERY.md)

[Interaktive Browser-Demo: MCU-Weboberfläche und Display](https://icecube20.github.io/Open-Fume-Extractor/demo/) · [Umfang und Grenzen](../../demo/README.md)

Dieses Handbuch beschreibt MCU **2.2.9RC** und die zugehörigen Modul-/Displayversionen in der [Firmwarematrix](versions.md). Die native Home-Assistant-Integration hat einen eigenen Versionszyklus. Funktionen hängen vom konkreten Board, Modul und Profil ab.

## Einstieg

1. [Hardware identifizieren und Pinout prüfen](hardware.md).
2. [Erstinstallation und Netzwerkeinrichtung](installation.md) durchführen.
3. [Module suchen und Signalweg auswählen](mcu.md), danach reale Ein-/Ausgänge testen.
4. [Alarme und Rückmeldungen prüfen](diagnostics.md), bevor Automatisierungen dauerhaft aktiv werden.

**MCU-S3:** Beim Wechsel vom alten Layout auf zwei 5-MiB-OTA-Slots zuerst sichern, vollständig löschen und per USB flashen. Normales App-OTA ändert die Partitionstabelle nicht. Bereits migrierte Geräte müssen nicht erneut gelöscht werden.

## Kapitel

- [Einrichtung und erster Start](installation.md)
- [Hardware und Pinbelegung](hardware.md)
- [MCU-Bedienung und Netzwerk](mcu.md)
- [Module und Geräteschnittstellen](modules.md)
- [Displays, Ausrichtung und Alarme](displays.md)
- [Routing und Logikdesigner](automation.md)
- [Fan/IO: GPIO, RPM und LEDs](fan-io.md)
- [Universal-RS232-/Modbus-Profile](profiles.md)
- [Home Assistant und MQTT](home-assistant.md)
- [USB und SD](storage.md)
- [Audio und eigene Sounds](audio.md)
- [Firmware- und C6-Updates](updates.md)
- [Firmware selbst kompilieren](building.md)
- [Alarme und Fehlersuche](diagnostics.md)
- [CLI, Reset- und Absturzdiagnose](node-crash-diagnostics.md)
- [Sicherheit, HTTPS und TLS](security.md)
- [OFE-Bus und lokale Schnittstellen](bus.md)
- [Entwickler- und Quellcodereferenz](reference.md)
- [Aktuelle Firmwarematrix](versions.md)

## Versionen und Downloads

Diagnose: [Node-CLI und eigener MCU-CLI-Reiter](../Node-CLI.md).
Für alle sieben Busmodule und vier Displays verfügbar, lokal und über die MCU.
`resetinfo`, `faults` und `crash download` sind im aktuellen Firmwarestand enthalten. Der [OFE Crash Viewer](../../tools/crash-report-viewer/README.md) wertet heruntergeladene Core Dumps mit der passenden ELF lokal am PC aus.

Die [Firmwarematrix](versions.md) wird aus Versionsmakros und dem veröffentlichten Katalog erzeugt. [Firmwaredateien und Prüfsummen](../FIRMWARE.md) enthalten die Downloads. Normale signierte `.bin` für OTA; `-merged.bin` für vollständige USB-Installation ab `0x0`. Zielboard und Siliziumrevision müssen passen.

## Historische Referenzen

[Technische Berichte und Release-Hinweise](../REFERENCE-INDEX.md) bleiben erhalten. Sie dokumentieren ihren damaligen Stand, teilweise nur in der ursprünglichen Sprache. Alte Tests, Taktraten und Fehlerursachen sind keine aktuelle Freigabe. Die aktuellen Handbuchkapitel sind vollständig in Deutsch und Englisch vorhanden.

## Dokumentation Pflegen

Beide Sprachen gemeinsam ändern. Versionsmatrizen nach Quellen-/Katalogänderungen neu erzeugen und prüfen:

```powershell
python -m pip install -r tools/requirements-docs.txt
python tools/check_documentation.py --write
python tools/check_documentation.py
python -m unittest discover -s tools/tests -p test_documentation.py
```

Der Prüfer kontrolliert Sprachpaare, aktuelle lokale Links/Überschriften, Quellversionen, Veröffentlichungskatalog und ausgewählte Kapazitäts-/Partitionsgrenzen. Er ersetzt keine Hardwareprüfung.
