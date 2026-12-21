# Universal-RS232- und Modbus-Profile

[Handbuch](README.md) | [English](../en/profiles.md)

Gilt für die [aktuelle Firmwarematrix](versions.md).
## Ablauf und Grenzen
Bis zu 32 Profil-Entitäten, Profiltext maximal 8192 Byte; benutzerdefinierte Entitäts-IDs beginnen bei 20. System-/Diagnoseentitäten bleiben separat.
1. Modulkarte öffnen und grafischen Profil-/Register-Editor oder Expertentext wählen.
2. Passendes Profil importieren oder aus der Gerätebeschreibung erstellen.
3. Entwurf prüfen; Anfragen und Schreibwerte zunächst ungefährlich testen.
4. Ausdrücklich generieren/speichern und ans Modul übertragen.
5. Descriptor zurücklesen: `profile_active=yes` und `descriptor_truncated=0` kontrollieren.
Import/Export funktioniert auf S3 über Browserdateien, auf P4 zusätzlich über USB/SD. `.ofeprofile`, `.txt` und unterstützte `.json`-Editorformate nur für den passenden Editortyp laden. Dateiauswahl übernimmt nichts automatisch.
## Profilkopf und Entitäten
Gemeinsame Angaben sind `profile`, `station`, `baud`, `frame`, `protocol` und `checksum`; Universal zusätzlich beispielsweise `line_end`, Modbus Slaveadresse und Pollzeiten.
Entitäten deklarieren Typ, Namen, Schlüssel, Zugriff `ro/wo/rw`, Einheit, Min/Max/Schritt sowie passende Lesen-/Schreiben-Angaben. Verfügbare Typen umfassen Binärsensor, Sensor, Zahl, Schalter, Auswahl und Text. Gerätefähigkeit, nicht nur der Anzeigename, bestimmt zulässige Aktionen.
| Rolle | Bedeutung |
| --- | --- |
| `main_input` | als Absaug-/Logikeingang geeignet |
| `main_output_enable` | Hauptausgang ein/aus |
| `main_output_power` | Hauptleistung |
| `output_enable` | zusätzlicher schaltbarer Ausgang |
Rollen nur vergeben, wenn das reale Gerät sie tatsächlich erfüllt.
## Universal RS232
UART-Framing und elektrische Schnittstelle passend zum Gerät wählen. Anfrage, Antwortmuster und Wertformat aufzeichnen. Beispiel eines ASCII-Werts: `entity.1.set=d{value:03}` formatiert drei Stellen. Binärfelder benötigen vollständige Hex-Bytes, keine halben Nibbles.
`poll`, `match`, `set`, Skalierung, Zeitbasis/Anzeige und gegebenenfalls `repeat_on_ms`/`repeat_off_ms` bestimmen das Verhalten. Wiederholte Schreibbefehle nur dort verwenden, wo das Gerät sie verlangt.
## Modbus RTU
Slaveadresse, Funktion, nullbasierte Registeradresse, Datentyp, Skalierung und `poll_ms` festlegen. Bei Lese-/Schreib-Entitäten unterscheiden sich gegebenenfalls `read_func` und Schreibfunktion. Dokumentierte Gerätegrenzen einhalten.
Mit einem bekannten Slave bzw. Simulator prüfen. Falsche Slaveadresse, Registerbasis, Parität, CRC oder Antwortlänge nicht durch großzügigere Alarmunterdrückung umgehen.
## Sollwert und Rückmeldung
Bei `wo` ist der gesendete Sollzustand keine bestätigte Geräteantwort. Nach Neuladen nicht fälschlich einen unbekannten Zustand als Aus interpretieren. Die Profilbeschreibung muss festlegen, ob eine echte Rücklesung möglich ist.
Lokaler Verbindungsstatus, wiederholte Antwort-Timeouts, Prüfsummen- und Protokollfehler sind getrennte Diagnosen. Optionales Stummschalten ändert keine Busparameter und heilt keine Kommunikation.
Beispielprofile liegen im [Profilordner](../../profiles/); tiefergehende Originalformate stehen im [Referenzindex](../REFERENCE-INDEX.md).
