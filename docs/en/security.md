# Login, TLS and Data Security

[Handbook](README.md) | [Deutsch](../de/security.md)

Applies to the [current firmware matrix](versions.md).
## Access Control
Replace factory web credentials during setup, use distinct credentials and operate the MCU in a trusted local network. Direct router port forwarding is not normal setup. Configure segmentation or secured remote access externally.
HTTP does not encrypt credentials or content. Authentication and Origin/CSRF checks protect state-changing application routes as additional controls; they do not replace encrypted transport.
## Web HTTPS Is a Build Option
`OFE_WEB_HTTPS_ENABLE=0` is the default. HTTPS is an explicitly built/tested optional path, not enabled by the MQTT checkbox. Update URLs and native HA configuration after switching protocols.
A self-signed certificate for a private IP is not automatically trusted like a public Internet certificate. Browsers need deliberate trust/an exception. Do not blindly accept an unexpected certificate change.
Browser trust is insufficient for HA. Configure the correct SHA-256 certificate fingerprint or normal CA trust separately; without a pin, normal CA verification remains active. Verify and reconfigure after certificate replacement.
## MQTT TLS Is Independent
Configure broker TLS with the correct port, host and CA. Missing/invalid CA is reported rather than silently falling back to insecure verification. Do not confuse a trusted CA certificate with a private key.
Encrypted transport does not replace broker topic access control. Do not share MCU identities across independent installations.
## Updates and Keys
Release OTA requires a valid Ed25519 signature and matching target/chip/revision. Developer switches are for controlled private builds, not routine repair of an incompatible file.
Keep signing private keys outside the repository. Self-built firmware with a different key needs matching device trust. USB installation and routine signed OTA are separate paths.
## Sensitive Files and Recovery
MCU backups contain WiFi/web/MQTT credentials and certificates. Do not publish them. Back up sounds and module profiles separately; full flash erase removes local data.
If web credentials are lost, use local serial `webauth reset` and replace the restored default again. `network reset` clears networking and restarts setup; do not use it as the first arbitrary diagnostic.
Review firmware/library changes and test the matching boards. This documentation is not a security certification and does not make the product a safety-rated controller.
