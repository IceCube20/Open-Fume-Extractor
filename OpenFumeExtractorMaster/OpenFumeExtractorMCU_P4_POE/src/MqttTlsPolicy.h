#pragma once
#include <Arduino.h>

namespace ofe_mqtt_tls {
constexpr int MissingCa = -10;
constexpr size_t MaxCaBytes = 16384;
inline bool validPem(const String& pem) {
  return pem.length() && pem.length() <= MaxCaBytes &&
    pem.indexOf("-----BEGIN CERTIFICATE-----") >= 0 &&
    pem.indexOf("-----END CERTIFICATE-----") >= 0;
}
inline bool validConfig(bool tls, const String& pem) { return pem.length() <= MaxCaBytes && (!tls || validPem(pem)); }
}
