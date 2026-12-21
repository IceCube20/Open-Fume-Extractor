# Entwickler- und Quellreferenz

[Handbuch](README.md) | [English](../en/reference.md)

Gilt für die [aktuelle Firmwarematrix](versions.md).
## Verantwortlichkeiten
| Quellpfad | Aufgabe |
| --- | --- |
| `OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src` | gemeinsame MCU-Anwendung, Web, Scheduler, MQTT, Logik |
| `OpenFumeExtractorMCU_P4` und `OpenFumeExtractorMCU_P4_POE` | vorbereitete boardgenaue MCU-Sketche |
| `Module/<Modul>` | lokales Geräteprotokoll, GPIOs, gespeicherte Modulkonfiguration |
| `tools/boards` | Board-/SDK-Vorbereitung und Image-/Partitionsprüfungen |
| `tools/tests` | Quell-, native, Browser- und SDK-Prüfungen |
| `flasher` und `firmware` | veröffentlichter Katalog, Manifeste und Images |
| `updates` | boardgenaue C6-Freigaben |
Diese Pfade sind historische technische Bezeichner. Sichtbare Produktbezeichnungen bleiben MCU-S3/MCU-P4; blindes Umbenennen von Protokollzielen oder Update-URLs kann Kompatibilität brechen.
## Serielle CLI
115200 Baud, vollständige Zeilen senden. Mit `help` die tatsächlich vorhandenen Befehle der jeweiligen Firmware lesen.
| MCU-Befehl | Zweck |
| --- | --- |
| `status`, `modules`, `module 0x50` | Zustand und Moduldetails |
| `routes`, `bus`, `network`, `mqtt` | gezielte Diagnose |
| `scan` | bewusste Suche |
| `monitor on` / `monitor off` | Protokollausgabe steuern |
| `webauth reset` | Webzugang auf kompilierte Vorgaben zurücksetzen |
| `network reset` | Netzwerk löschen und neu einrichten |
| `restart` | Neustart |
Display: `perf`, `perf auto on|off|status`; auf RGB `busdiag`/`busdiag reset`. Render-/Takt-/Resync-Befehle sind Versuchswerkzeuge, keine pauschalen FPS-Optimierungen.
## API und Datenmodelle
Weboberfläche und Integrationen nutzen authentifizierte lokale Endpunkte wie `/state`, `/logic/list`, `/update/c6/status` und `/usb`. Eine URL ist keine Zusicherung einer beliebigen öffentlichen Schreib-API. Routenschema, Authentifizierung und CSRF aus dem aktuellen Quellhandler übernehmen.
Taskübergreifende Status-Snapshots gehören ihrem Produzenten; LVGL-Objekte nur im GUI-Kontext verändern. Vollständige Paket-/Profil-Längen validieren, bevor Zustände veröffentlicht werden. OTA-/Storage-Arbeit nicht unter gemeinsamen Bus-/Statussperren blockieren.
Neue Modulfähigkeiten brauchen passende Descriptor-, MCU-, Display-, MQTT- und native-HA-Behandlung. Unbekannte Messwerte nicht durch gültig aussehende Nullen ersetzen.
## Dokumentation und Tests pflegen
Die Kapitel in `docs/de` und `docs/en` sind aktuelle Handbücher. Sprachwechsel und Themenumfang müssen paarig bleiben. Die automatisch erzeugte [Versionsmatrix](versions.md) und Quellfaktenprüfungen verhindern stille veraltete Zahlen.
Historische Versuchs-/Fehlerberichte stehen im [Referenzindex](../REFERENCE-INDEX.md). Ihre Versionsstände und damaligen Testergebnisse werden nicht nachträglich als aktuelle Freigabe umgedeutet.
Für Funktionsänderungen passende Tests unter `tools/tests` wählen. Alarmseiten werden mit `python tools/tests/check_display_alarm_pages.py` geprüft; die Dokumentationsprüfung wird unten im Handbuch beschrieben.
## Veröffentlichen
Nur freigegebene Community-Images veröffentlichen. Vorher Zielversion, Quellhashes, Architekturen, P4-Revisionen, Merge-App und tatsächliche Partitionstabellen prüfen. Signierte OTA-Pakete und vollständige Images sind unterschiedliche Dateien.
Der vorhandene GitHub-Actions-Ablauf veröffentlicht Firmwareassets bei Katalog-/Firmwareänderungen und den Web-Flasher über Pages. Eine reine Dokuänderung braucht keine neue Firmwareversion und keine neu signierten Images.
Keine privaten Konfigurationen, Schlüssel, SDK-Archive oder unredigierten Geräteaufnahmen veröffentlichen. Vor einem öffentlichen Fehlerbericht und vor Änderungen an generierten Dateien vorhandene Benutzeränderungen prüfen.
