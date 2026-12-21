#pragma once
#include "WebRequestSecurity.h"
#include "WebSetupSession.h"
#include <atomic>

// Web security headers, CSRF, captive portal guard and HTTP auth.
static const char* WEB_COLLECT_HEADERS[] = {"Host", "Origin", "Referer", "X-CSRF-Token", "If-None-Match", "Cookie"};
static char web_csrf_token[17] = {0};
static ofe_web_security::SetupSession web_setup_session;
static std::atomic<uint32_t> web_setup_auth_epoch{1};
static uint32_t web_setup_grant_epoch = 0;

static void web_setup_session_invalidate() {
  web_setup_auth_epoch.fetch_add(1, std::memory_order_relaxed);
}

static bool web_setup_session_ok() {
  if (!captive_active || web_password_change_required ||
      web_setup_grant_epoch != web_setup_auth_epoch.load(std::memory_order_relaxed)) return false;
  const String cookie = web.header("Cookie");
  return web_setup_session.accepts(cookie.c_str(), cookie.length(), uint32_t(web.client().remoteIP()), millis());
}

static void web_setup_session_begin() {
  web_setup_session.clear();
  if (!captive_active) return;
  char token[33];
  snprintf(token, sizeof(token), "%08lx%08lx%08lx%08lx", (unsigned long)esp_random(),
           (unsigned long)esp_random(), (unsigned long)esp_random(), (unsigned long)esp_random());
  web_setup_session.begin(token, uint32_t(web.client().remoteIP()), millis());
  web_setup_grant_epoch = web_setup_auth_epoch.load(std::memory_order_relaxed);
  String cookie = String(ofe_web_security::SETUP_COOKIE_NAME) + "=" + token;
  cookie += F("; Path=/config; Max-Age=600; HttpOnly; SameSite=Strict");
#if OFE_WEB_HTTPS_ENABLE
  cookie += F("; Secure");
#endif
  web.sendHeader("Set-Cookie", cookie);
}

static void web_security_headers(bool cacheable_private = false) {
  web.sendHeader("Cache-Control", cacheable_private
      ? "private, no-cache, max-age=0, must-revalidate"
      : "no-store");
  web.sendHeader("X-Frame-Options", "DENY");
  web.sendHeader("X-Content-Type-Options", "nosniff");
  web.sendHeader("Referrer-Policy", "same-origin");
}

static bool web_same_origin_value(const String& value, const String& host) {
  return ofe_web_security::sameOrigin(value.c_str(), value.length(), host.c_str(), host.length());
}

static bool web_post_origin_ok() {
  if (web.method() == HTTP_GET) return true;
  const String host = web.header("Host");
  const String origin = web.header("Origin");
  const String referer = web.header("Referer");
  if (origin.length()) return web_same_origin_value(origin, host);
  if (referer.length()) return web_same_origin_value(referer, host);
  return true;
}

static void web_csrf_init() {
  if (web_csrf_token[0]) return;
  static const char hex[] = "0123456789abcdef";
  uint32_t a = esp_random();
  uint32_t b = esp_random();
  for (uint8_t i = 0; i < 8; ++i) web_csrf_token[i] = hex[(a >> (28 - i * 4)) & 0x0F];
  for (uint8_t i = 0; i < 8; ++i) web_csrf_token[8 + i] = hex[(b >> (28 - i * 4)) & 0x0F];
  web_csrf_token[16] = 0;
}

static bool web_csrf_ok() {
  if (web.method() == HTTP_GET) return true;
  web_csrf_init();
  String token = web.header("X-CSRF-Token");
  if (!token.length()) token = web.arg("csrf");
  return token.length() == 16 && token == web_csrf_token;
}

static bool web_block_captive_non_config() {
  if (!captive_active) return false;
  if (web.method() == HTTP_GET) web_redirect_config();
  else web.send(403, "text/plain; charset=utf-8", "setup mode: only network configuration is available");
  return true;
}

static bool web_password_change_blocked() {
  if (!web_password_change_required) return false;
  const String path = web.uri();
  if (path == "/config" || path == "/config/save" || path == "/config/password") return false;
  if (web.method() == HTTP_GET) {
    web.sendHeader("Location", "/config", true);
    web.send(302, "text/plain; charset=utf-8", "");
    return true;
  }
  web.send(428, "text/plain; charset=utf-8", "Set a new web password on /config before continuing");
  return true;
}

static bool web_check_credentials() {
#if WEB_AUTH_ENABLE
  if (!web.authenticate(web_auth_user, web_auth_password)) {
    web.requestAuthentication(BASIC_AUTH, "Open Fume Extractor");
    return false;
  }
#endif
  return true;
}

static bool web_require_auth(bool cacheable_private) {
  web_security_headers(cacheable_private);
  if (web_block_captive_non_config()) return false;
  if (!web_post_origin_ok()) {
    web.send(403, "text/plain; charset=utf-8", "forbidden origin");
    return false;
  }
  if (!web_csrf_ok()) {
    web.send(403, "text/plain; charset=utf-8", "bad csrf token");
    return false;
  }
  if (!web_check_credentials()) return false;
  if (web_password_change_blocked()) return false;
  if (hosted_c6_busy() && web.method()!=HTTP_GET) {
    const String path=web.uri();
    if (path.startsWith("/config") || path.startsWith("/update/master") || path.startsWith("/update/module") ||
        path.startsWith("/display-link") || (path=="/restart" && hosted_c6_radio_owned()
#if defined(CONFIG_IDF_TARGET_ESP32P4)
        && !hosted_c6().canRestart()
#endif
        )) {
      web.send(409,"text/plain; charset=utf-8","C6 update active");return false;
    }
  }
  return true;
}
static bool web_require_config_auth() {
  web_security_headers();
  if (hosted_c6_busy()) {web.send(409,"text/plain; charset=utf-8","C6 update active");return false;}
  if (!web_post_origin_ok()) {
    web.send(403, "text/plain; charset=utf-8", "forbidden origin");
    return false;
  }
  if (!web_csrf_ok()) {
    web.send(403, "text/plain; charset=utf-8", "bad csrf token");
    return false;
  }
  if (web_password_change_blocked()) return false;
  // Only first setup (or an explicit webauth reset) may bypass credentials.
  if (captive_active && web_password_change_required) return true;
#if WEB_AUTH_ENABLE
  if (captive_active) {
    if (web_setup_session_ok() || web.authenticate(web_auth_user, web_auth_password)) return true;
    // Captive mini-browsers must not depend on a native Basic-auth dialog.
    web_handle_setup_login_page(false);
    return false;
  }
#endif
  return web_check_credentials();
}
