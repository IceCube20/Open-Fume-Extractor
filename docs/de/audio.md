# P4-Audio und eigene Sounds

[Handbuch](README.md) | [English](../en/audio.md)

Gilt für die [aktuelle Firmwarematrix](versions.md).
## Einrichtung
Die unterstützten Waveshare-P4-MCUs besitzen ES8311-/I2S-Lautsprecherausgabe; MCU-S3 nicht. Lautsprecher nur passend zur Boardbeschaltung anschließen, keine Lautsprecherlast direkt an GPIO.
Unter Netzwerk/System Audio aktivieren, Lautstärke wählen und getrennte Klänge für Start, Warnung, Fehler und kritischen Fehler zuordnen. Probehören testen, dann Audio übernehmen. Standard ist Audio aus und 20 % Lautstärke.
Ein fehlender Haupteingang/-ausgang ist eine Warnung. Fehler eines benötigten Hauptausgangs sind für die Audio-Priorität kritisch; andere Modulfehler erhalten den normalen Fehlerton. Die visuelle Alarmfarbe allein unterscheidet diese beiden Audio-Prioritäten nicht.
Neue Fehlerbits und Eskalationen lösen Töne aus, nicht jede Statusabfrage. Kritische Töne können je nach Einstellung einmalig oder alle 15/30/60/120 Sekunden erfolgen und eine Startmelodie unterbrechen.
## Eigene Sounds
Vier feste Slots. Browserdatei oder P4-USB/SD-Datei auswählen, importieren, Probehören und danach dem Ereignis zuordnen. Ein gespeicherter Slot muss nicht dauerhaft auf USB/SD verfügbar bleiben.
Quelle höchstens 2 MiB und 10 Sekunden. WAV/MP3 bevorzugen; OGG/M4A/AAC/FLAC hängen vom Browserdecoder ab. Der Browser konvertiert lokal nach Mono-PCM-WAV, 16 Bit, 16 kHz. Die MCU prüft das kanonische WAV zusätzlich; nicht jede beliebige WAV-Variante ist direkt passend.
Pro Slot maximal 320044 Byte. Ein abgespielter Slot kann nicht gleichzeitig ersetzt/gelöscht werden. Fehlt ein eigener Clip oder ist er belegt, verwendet die automatische Alarmierung den Standardton; Probehören kann einen Fehler melden.
## Speichern und Sichern
Clips liegen in LittleFS und bleiben bei normalem OTA/Neustart erhalten. Vollständiges Löschen oder Dateisystemformatierung entfernt sie. Das JSON-Konfigurationsbackup enthält die Zuordnung, nicht die Audiodateien: Originale separat behalten.
Ein fehlgeschlagener Import soll die bisherige Datei nicht ersetzen. Bei unterbrochenem Upload Zustand nach Wiederverbindung prüfen, nicht blind mehrfach erneut starten.
## Sound Editor
Der [OFE Sound Editor](https://icecube20.github.io/Open-Fume-Extractor/tools/sound-editor/) erstellt kompatible Clips im Browser; eine portable [ZIP-Version](../../tools/OFE-Sound-Editor.zip) ist verfügbar. Der Gong ist selbst synthetisiert, keine originale Fahrzeugaufnahme.
Audio ist eine zusätzliche Rückmeldung, kein Ersatz für zuverlässige Alarmanzeige oder eine sicherheitsgerichtete Abschaltung.
