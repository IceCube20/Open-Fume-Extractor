# Anmeldung, TLS und Datensicherheit

[Handbuch](README.md) | [English](../en/security.md)

Gilt für die [aktuelle Firmwarematrix](versions.md).
## Zugangsschutz
Werks-Webpasswort bei Einrichtung ändern, eindeutige Zugangsdaten verwenden und die MCU nur in einem vertrauenswürdigen lokalen Netz betreiben. Keine direkte Router-Portfreigabe als normale Einrichtung. Netzwerksegmentierung oder gesicherter Fernzugang sind extern zu konfigurieren.
HTTP verschlüsselt Zugangsdaten und Inhalte nicht. Die Anwendung schützt mutierende Routen zusätzlich mit Authentifizierung sowie Origin-/CSRF-Prüfungen; das ersetzt keinen verschlüsselten Transport.
## Web-HTTPS ist ein Buildschalter
`OFE_WEB_HTTPS_ENABLE=0` ist der Standard. HTTPS ist ein bewusst gebauter und getesteter optionaler Pfad, nicht durch einen MQTT-Haken aktiviert. Nach Protokollwechsel die URL und native HA-Konfiguration anpassen.
Ein selbstsigniertes Zertifikat für eine private IP ist nicht automatisch wie ein öffentlich vertrauenswürdiges Internetzertifikat akzeptiert. Browser müssen ihm bewusst vertrauen bzw. eine Ausnahme setzen. Eine unerwartete Zertifikatsänderung nicht blind bestätigen.
In HA ist Browser-Vertrauen nicht ausreichend. Ein korrekter SHA-256-Zertifikat-Fingerabdruck oder normales CA-Vertrauen wird separat benötigt; ohne Pin bleibt die reguläre CA-Prüfung aktiv. Zertifikatswechsel erfordert überprüfte Neukonfiguration.
## MQTT-TLS ist unabhängig
TLS für MQTT mit passendem Brokerport, Host und CA konfigurieren. Fehlende/ungültige CA wird gemeldet; kein stiller unsicherer Fallback. Einen vertrauenswürdigen CA-Inhalt nicht mit einem privaten Schlüssel verwechseln.
Auch ein verschlüsselter Brokerweg ersetzt keine Zugriffskontrolle auf Topics. Keine gemeinsamen MCU-Identitäten für unabhängige Installationen verwenden.
## Updates und Schlüssel
Release-OTA verlangt gültige Ed25519-Signatur und passendes Ziel/Chip-/Revisionsprofil. Ein Entwicklerschalter ist nur für kontrollierte private Builds, kein normaler Weg zur Reparatur einer falschen Datei.
Private Signierschlüssel bleiben außerhalb des Repositorys. Selbst gebaute Firmware mit eigenem Schlüssel benötigt das dazu passende Vertrauen im Ziel. USB-Installation und normale signierte OTA sind verschiedene Wege.
## Sensible Dateien und Wiederherstellung
MCU-Backups enthalten WLAN-, Web- und MQTT-Zugangsdaten/Zertifikate. Nicht öffentlich hochladen. Eigene Sounds und Modulprofile zusätzlich sichern; Vollflash-Löschen löscht lokale Daten.
Bei vergessenen Webzugangsdaten lokal per serieller CLI `webauth reset` nutzen; danach Werkszugang erneut ändern. `network reset` löscht Netzwerkdaten und startet die Einrichtung neu, nicht als ersten beliebigen Diagnoseversuch verwenden.
Firmware-/Bibliotheksaktualisierungen gezielt prüfen und auf den passenden Boards testen. Diese Dokumentation ist keine Sicherheitszertifizierung und erklärt das Gerät nicht zu einer sicherheitsgerichteten Steuerung.
