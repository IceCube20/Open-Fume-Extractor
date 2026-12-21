> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# MCU Setup Login: iPhone Captive Window

## Deutsch

Ab Quellstand 2.1.99RC bleibt die Netzwerkeinrichtung nach dem ersten
Webpasswortwechsel ohne erneuten nativen HTTP-Basic-Dialog bedienbar.
Der bisherige Ablauf leitete nach dem Speichern auf `/config` weiter, wo bereits
das neue Passwort galt. Das iPhone-WLAN-Anmeldefenster zeigte beim Besitzer an
diesem Wechsel nur eine weiße Seite; Android zeigte die Anmeldung an.

Nach erfolgreichem Speichern erhält der Setup-Client eine zufällige, nur im RAM
gültige Sitzung für zehn Minuten. Die Antwort leitet per HTTP 303 auf die
Konfiguration weiter. Fehlt die Sitzung oder ist sie abgelaufen, zeigt die MCU
ein normales Anmeldeformular für Benutzername und Webpasswort statt des nativen
Basic-Auth-Dialogs. Der Standardbenutzer ist `admin`, sofern nicht geändert.

- Nur Konfigurationsrouten im aktiven Setup-/Captive-Modus akzeptieren diese Sitzung.
- Normale LAN-Seiten, HA/API, OTA und andere Nicht-Konfigurationsrouten erhalten
  dadurch keinen zusätzlichen Zugang. Die bisherige Basic-Anmeldung bleibt erhalten.
- Die Sitzung ist kurzlebig und an den vom Webserver gesehenen Client gebunden;
  der HTTPS-Proxy bleibt dabei der direkte Backend-Client.
- Cookie: `Path=/config`, `HttpOnly`, `SameSite=Strict`, zehn Minuten.
  HTTPS-Builds setzen zusätzlich `Secure`.
- CSRF- und Origin-Prüfungen bleiben auch für das Anmeldeformular aktiv.
  Ein fehlgeschlagenes Speichern oder falsches Passwort erzeugt keine Sitzung.
- Passwortänderung, Zurücksetzen des Web-Logins und ein neuer Setup-AP machen
  vorherige Sitzungen ungültig. Im normalen Netzwerk werden sie nicht akzeptiert.
- Passwörter und Sitzungstoken stehen weder in URLs noch in der Anmeldeseite.

Falls die ältere Firmware im iPhone-Fenster hängen bleibt: Mit dem OFE-WLAN
verbunden bleiben und in Safari direkt `http://192.168.4.1/config` öffnen.
Das bereits gespeicherte neue Webpasswort verwenden; kein erneuter Werksreset
ist allein wegen dieses Problems nötig.

## English

Source version 2.1.99RC continues network setup after the first password change
using a ten-minute RAM-only setup session and an HTTP 303 redirect. Missing or
expired sessions use a normal HTML sign-in form rather than depending on a
native HTTP-Basic challenge inside a captive mini-browser.

The session is accepted only for configuration routes while captive setup is
active. Normal LAN/HA/API/OTA authentication is unchanged. The cookie is scoped
to `/config`, HttpOnly and SameSite=Strict, with Secure in HTTPS builds.
Origin and CSRF checks remain mandatory for writes. Credential changes/reset,
AP restart and session expiry invalidate the continuation; no credential is
placed in a URL or reflected into the login page.

Native tests use the production security/password/login handlers for HTTP and
HTTPS. Browser fixtures check redirects, actual C++ login markup, cookie scope,
retry and mobile/desktop layout in German and English. SDK syntax checks cover
all three MCUs. These checks do not replace testing the actual iPhone captive
window; no complete firmware is built or flashed by these tests.

After these checks, the owner confirmed on a real iPhone that saving the new
password leads directly to network setup without the white page.

If the S3 5-MiB partition migration is already installed, this login change does
not require another full-flash erase. Otherwise follow the
[S3 partition migration](MCU-S3-5MiB-OTA-2.1.98RC.md) first.

Apple's user guidance: [Captive Wi-Fi networks on iPhone/iPad](https://support.apple.com/en-us/102554).
