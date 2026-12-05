#include "MasterBuildConfig.h"
#include "OfeWebTls.h"
#if OFE_WEB_HTTPS_ENABLE
#include "WebTlsProxy.h"
#include <Preferences.h>
#include <esp_heap_caps.h>
#include <esp_tls.h>
#include <esp_https_server.h>
#include <esp_random.h>
#include <esp_idf_version.h>
#include <lwip/sockets.h>
#include <lwip/tcp.h>
#if ESP_IDF_VERSION < ESP_IDF_VERSION_VAL(5, 5, 5)
#error "OFE HTTPS requires the tested ESP-IDF 5.5.5 (Arduino 3.3.12) or newer"
#endif
#if !CONFIG_LWIP_NETIF_LOOPBACK || !CONFIG_MBEDTLS_TLS_SERVER
#error "OFE HTTPS requires SDK loopback and mbedTLS server support"
#endif
#include <new>
#include <time.h>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/pk.h>
#include <mbedtls/x509_crt.h>
#include <mbedtls/oid.h>
#include <mbedtls/sha256.h>
#if defined(CONFIG_IDF_TARGET_ESP32P4)
#include "WebTlsMemory.h"
#endif

namespace {
constexpr const char* IdentityNamespace = "ofehttps";
constexpr uint32_t HandshakeMs = 4000;
#if defined(CONFIG_IDF_TARGET_ESP32P4)
constexpr unsigned Clients = 4;
#else
constexpr unsigned Clients = 1;
#endif
OfeWebTls* active_server = nullptr;
bool tls_memory_ready = false;
int deviceRandom(void*, unsigned char* out, size_t size) { esp_fill_random(out, size); return 0; }
bool sdkServerTicketsAvailable() {
#if defined(CONFIG_ESP_TLS_SERVER_SESSION_TICKETS) && CONFIG_ESP_TLS_SERVER_SESSION_TICKETS && \
    defined(CONFIG_MBEDTLS_SERVER_SSL_SESSION_TICKETS) && CONFIG_MBEDTLS_SERVER_SSL_SESSION_TICKETS
  return true;
#else
  return false;
#endif
}
esp_err_t startSdkHttps(httpd_handle_t* server, httpd_ssl_config_t* config) {
  if (!server || !config) return ESP_ERR_INVALID_ARG;
  const esp_err_t result = httpd_ssl_start(server, config);
  // Tickets are optional. Retry only this capability error, still using TLS,
  // the same certificate/key and all unchanged HTTP/security settings.
  if (result != ESP_ERR_NOT_SUPPORTED || !config->session_tickets || *server) return result;
  config->session_tickets = false;
  return httpd_ssl_start(server, config);
}
void* externalMemory(size_t bytes) {
  void* p = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return p ? p : heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}
time_t certificateTime() {
  time_t now = time(nullptr);
  if (now >= 1704067200) return now;
  // An offline setup AP has no NTP. Anchor first issuance to the build date,
  // not 1970, and allow two days of timezone/clock skew in notBefore.
  char month[4] = {}; int day = 1, year = 2026;
  sscanf(__DATE__, "%3s %d %d", month, &day, &year);
  const char* months = "JanFebMarAprMayJunJulAugSepOctNovDec";
  const char* found = strstr(months, month);
  struct tm date = {};
  date.tm_year = year - 1900; date.tm_mon = found ? int(found - months) / 3 : 0;
  date.tm_mday = day; date.tm_hour = 12;
  return mktime(&date);
}
}

struct OfeWebTls::Identity {
  uint32_t version = 1;
  uint64_t uid = 0;
  char cert[2048] = {}, key[512] = {};
};

bool OfeWebTls::configureMemory() {
#if defined(CONFIG_IDF_TARGET_ESP32P4)
  tls_memory_ready = ofe_web_tls_memory::configure();
  return tls_memory_ready;
#else
  return true;
#endif
}

bool OfeWebTls::begin(uint64_t uid, const char* hostname, CurrentIp current, const IPAddress* extra, size_t count) {
  uid_ = uid; current_ = current;
  snprintf(hostname_, sizeof(hostname_), "%s", hostname);
  extra_count_ = count > 3 ? 3 : count;
  for (size_t i = 0; i < extra_count_; ++i) extra_[i] = extra[i];
  if (xTaskCreatePinnedToCore(task, "web-tls", 12288, this, 1, nullptr, 0) != pdPASS) {
    state_ = MemoryError; return false;
  }
  return true;
}
const char* OfeWebTls::status() const {
  switch (state_.load()) {
    case Waiting: return "waiting for IP";
    case Initializing: return "preparing certificate";
    case Ready: return "ready";
    case IdentityError: return "certificate/storage error";
    case MemoryError: return "insufficient memory";
    default: return "TLS listener failed";
  }
}
const char* OfeWebTls::certificate() const { return state_.load() == Ready ? identity_->cert : ""; }
const char* OfeWebTls::fingerprint() const { return state_.load() == Ready ? fingerprint_ : ""; }
OfeWebTls::Metrics OfeWebTls::metrics() const {
  if (state_.load() != Ready) return {};
  return {proxy_->requests.load(), connections_.load(), proxy_->errors.load(),
          proxy_->uploaded.load(), proxy_->downloaded.load()};
}
bool OfeWebTls::eraseIdentity() {
  Preferences prefs;
  if (!prefs.begin(IdentityNamespace, false)) return false;
  const bool ok = !prefs.isKey("identity") || prefs.remove("identity");
  prefs.end(); return ok;
}
bool OfeWebTls::generateIdentity(IPAddress current) {
  mbedtls_pk_context key; mbedtls_pk_init(&key);
  mbedtls_x509write_cert cert; mbedtls_x509write_crt_init(&cert);
  mbedtls_entropy_context entropy; mbedtls_entropy_init(&entropy);
  mbedtls_ctr_drbg_context random; mbedtls_ctr_drbg_init(&random);
  const unsigned char personal[] = "OFE per-device HTTPS identity";
  bool ok = mbedtls_ctr_drbg_seed(&random, mbedtls_entropy_func, &entropy, personal, sizeof(personal)) == 0;
  if (ok) ok = mbedtls_pk_setup(&key, mbedtls_pk_info_from_type(MBEDTLS_PK_ECKEY)) == 0;
  if (ok) ok = mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1, mbedtls_pk_ec(key), mbedtls_ctr_drbg_random, &random) == 0;
  char subject[112]; snprintf(subject, sizeof(subject), "CN=%s,O=Open Fume Extractor", hostname_);
  unsigned char serial[16] = {};
  if (ok) ok = mbedtls_ctr_drbg_random(&random, serial, sizeof(serial)) == 0;
  serial[0] = (serial[0] & 0x7f) | 1;
  mbedtls_x509write_crt_set_version(&cert, MBEDTLS_X509_CRT_VERSION_3);
  mbedtls_x509write_crt_set_md_alg(&cert, MBEDTLS_MD_SHA256);
  mbedtls_x509write_crt_set_subject_key(&cert, &key);
  mbedtls_x509write_crt_set_issuer_key(&cert, &key);
  if (ok) ok = mbedtls_x509write_crt_set_subject_name(&cert, subject) == 0 &&
    mbedtls_x509write_crt_set_issuer_name(&cert, subject) == 0 &&
    mbedtls_x509write_crt_set_serial_raw(&cert, serial, sizeof(serial)) == 0 &&
    mbedtls_x509write_crt_set_basic_constraints(&cert, 0, -1) == 0 &&
    mbedtls_x509write_crt_set_key_usage(&cert, MBEDTLS_X509_KU_DIGITAL_SIGNATURE) == 0;
  char before[16], after[16]; struct tm date;
  time_t start = certificateTime() - 2 * 86400;
  gmtime_r(&start, &date); strftime(before, sizeof(before), "%Y%m%d%H%M%S", &date);
  time_t end = start + time_t(5 * 365 * 86400UL);
  gmtime_r(&end, &date); strftime(after, sizeof(after), "%Y%m%d%H%M%S", &date);
  if (ok) ok = mbedtls_x509write_crt_set_validity(&cert, before, after) == 0;
  mbedtls_x509_san_list names[5] = {};
  unsigned char ipv4[4][4] = {}; size_t name_count = 0;
  IPAddress ips[4] = {current};
  for (size_t i = 0; i < extra_count_; ++i) ips[i+1] = extra_[i];
  for (size_t i = 0; i < 1 + extra_count_; ++i) {
    if (ips[i] == IPAddress(0,0,0,0)) continue;
    bool duplicate = false;
    for (size_t j = 0; j < i; ++j) duplicate |= ips[i] == ips[j];
    if (duplicate) continue;
    for (unsigned j = 0; j < 4; ++j) ipv4[name_count][j] = ips[i][j];
    auto& name = names[name_count];
    name.node.type = MBEDTLS_X509_SAN_IP_ADDRESS;
    name.node.san.unstructured_name.p = ipv4[name_count];
    name.node.san.unstructured_name.len = 4;
    if (name_count) names[name_count-1].next = &name;
    ++name_count;
  }
  char dns[72]; snprintf(dns, sizeof(dns), "%s.local", hostname_);
  auto& name = names[name_count]; name.node.type = MBEDTLS_X509_SAN_DNS_NAME;
  name.node.san.unstructured_name.p = reinterpret_cast<unsigned char*>(dns);
  name.node.san.unstructured_name.len = strlen(dns);
  if (name_count) names[name_count-1].next = &name;
  mbedtls_asn1_sequence usage = {};
  usage.buf.tag = MBEDTLS_ASN1_OID;
  usage.buf.p = reinterpret_cast<unsigned char*>(const_cast<char*>(MBEDTLS_OID_SERVER_AUTH));
  usage.buf.len = MBEDTLS_OID_SIZE(MBEDTLS_OID_SERVER_AUTH);
  if (ok) ok = mbedtls_x509write_crt_set_subject_alternative_name(&cert, names) == 0 &&
    mbedtls_x509write_crt_set_ext_key_usage(&cert, &usage) == 0;
  if (ok) ok = mbedtls_pk_write_key_pem(&key, reinterpret_cast<unsigned char*>(identity_->key), sizeof(identity_->key)) == 0 &&
    mbedtls_x509write_crt_pem(&cert, reinterpret_cast<unsigned char*>(identity_->cert), sizeof(identity_->cert), mbedtls_ctr_drbg_random, &random) == 0;
  mbedtls_x509write_crt_free(&cert); mbedtls_pk_free(&key);
  mbedtls_ctr_drbg_free(&random); mbedtls_entropy_free(&entropy);
  return ok;
}
bool OfeWebTls::prepareIdentity(IPAddress current) {
  identity_ = static_cast<Identity*>(externalMemory(sizeof(Identity)));
  if (!identity_) return false;
  new (identity_) Identity{};
  Preferences prefs;
  if (!prefs.begin(IdentityNamespace, false)) return false;
  const size_t stored = prefs.getBytesLength("identity");
  bool ok;
  if (stored) {
    ok = stored == sizeof(Identity) && prefs.getBytes("identity", identity_, sizeof(Identity)) == sizeof(Identity) &&
      identity_->version == 1 && identity_->uid == uid_ && memchr(identity_->cert, 0, sizeof(identity_->cert)) &&
      memchr(identity_->key, 0, sizeof(identity_->key));
  } else {
    identity_->uid = uid_;
    ok = generateIdentity(current);
    if (ok) ok = prefs.putBytes("identity", identity_, sizeof(Identity)) == sizeof(Identity);
  }
  prefs.end();
  mbedtls_x509_crt cert; mbedtls_x509_crt_init(&cert);
  if (ok) ok = mbedtls_x509_crt_parse(&cert, reinterpret_cast<const unsigned char*>(identity_->cert), strlen(identity_->cert) + 1) == 0;
  mbedtls_pk_context key; mbedtls_pk_init(&key);
  if (ok) ok = identity_->key[0] && mbedtls_pk_parse_key(&key,
    reinterpret_cast<const unsigned char*>(identity_->key), strlen(identity_->key) + 1, nullptr, 0, deviceRandom, nullptr) == 0 &&
    mbedtls_pk_check_pair(&cert.pk, &key, deviceRandom, nullptr) == 0;
  mbedtls_pk_free(&key);
  unsigned char digest[32];
  if (ok) ok = mbedtls_sha256(cert.raw.p, cert.raw.len, digest, 0) == 0;
  if (ok) for (unsigned i = 0; i < sizeof(digest); ++i) snprintf(fingerprint_ + i * 2, 3, "%02x", digest[i]);
  mbedtls_x509_crt_free(&cert);
  return ok;
}
void OfeWebTls::task(void* context) { static_cast<OfeWebTls*>(context)->run(); vTaskDelete(nullptr); }
void OfeWebTls::run() {
#if defined(CONFIG_IDF_TARGET_ESP32P4)
  if (!tls_memory_ready) { state_ = MemoryError; Serial.println("[HTTPS] early TLS memory policy unavailable; no HTTP fallback"); return; }
#endif
  IPAddress ip;
  while (!current_ || (ip = current_()) == IPAddress(0,0,0,0)) vTaskDelay(pdMS_TO_TICKS(100));
  state_ = Initializing;
  if (!prepareIdentity(ip)) { state_ = IdentityError; Serial.println("[HTTPS] identity failed; no HTTP fallback"); return; }
  void* memory = externalMemory(sizeof(OfeWebTlsProxy));
  if (!memory) { state_ = MemoryError; Serial.println("[HTTPS] workspace allocation failed"); return; }
  proxy_ = new (memory) OfeWebTlsProxy{};
  const bool proxy_ready = proxy_->begin();
  const size_t internal_free = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!proxy_ready || internal_free < 65536) {
    Serial.printf("[HTTPS] startup stopped: backend=%u internal=%u B (need 65536 B)\n", unsigned(proxy_ready), unsigned(internal_free));
    proxy_->~OfeWebTlsProxy(); free(proxy_); proxy_ = nullptr; state_ = MemoryError; return;
  }
  httpd_ssl_config_t config = HTTPD_SSL_CONFIG_DEFAULT();
  config.transport_mode = HTTPD_SSL_TRANSPORT_SECURE;
  config.servercert = reinterpret_cast<const unsigned char*>(identity_->cert);
  config.servercert_len = strlen(identity_->cert) + 1;
  config.prvtkey_pem = reinterpret_cast<const unsigned char*>(identity_->key);
  config.prvtkey_len = strlen(identity_->key) + 1;
  config.tls_handshake_timeout_ms = HandshakeMs;
  config.port_secure = OFE_WEB_PUBLIC_PORT;
  config.httpd.task_priority = 1;
  config.httpd.core_id = 0;
  config.httpd.stack_size = 12288;
  config.httpd.max_open_sockets = Clients;
  config.httpd.max_uri_handlers = 7;
  config.httpd.max_resp_headers = 16;
  config.httpd.max_req_hdr_len = 4096;
  config.httpd.max_uri_len = 2048;
  config.httpd.lru_purge_enable = true;
  config.httpd.recv_wait_timeout = config.httpd.send_wait_timeout = 10;
  config.httpd.keep_alive_enable = true;
  config.httpd.keep_alive_idle = 15;
  config.httpd.keep_alive_interval = 5;
  config.httpd.keep_alive_count = 3;
  config.httpd.uri_match_fn = httpd_uri_match_wildcard;
  config.session_tickets = sdkServerTicketsAvailable();
  active_server = this;
  config.user_cb = [](esp_https_server_user_cb_arg_t* event) {
    if (event->user_cb_state == HTTPD_SSL_USER_CB_SESS_CREATE && active_server) {
      active_server->server_task_.store(xTaskGetCurrentTaskHandle());
      ++active_server->connections_;
      int fd = -1; const int no_delay = 1;
      if (esp_tls_get_conn_sockfd(event->tls, &fd) == ESP_OK && fd >= 0)
        setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &no_delay, sizeof(no_delay));
    }
  };
  httpd_handle_t server = nullptr;
  const bool tickets_requested = config.session_tickets;
  const esp_err_t start_error = startSdkHttps(&server, &config);
  if (tickets_requested && !config.session_tickets)
    Serial.println("[HTTPS] SDK rejected optional tickets; retrying encrypted server without tickets");
  if (start_error != ESP_OK) {
    Serial.printf("[HTTPS] SDK start failed: %s (0x%08x); no HTTP fallback\n", esp_err_to_name(start_error), unsigned(start_error));
    active_server = nullptr; proxy_->~OfeWebTlsProxy(); free(proxy_); proxy_ = nullptr;
    state_ = SocketError; return;
  }
  httpd_uri_t route = {};
  route.uri = "/*"; route.user_ctx = proxy_;
  route.handler = [](httpd_req_t* request) {
    auto* proxy = static_cast<OfeWebTlsProxy*>(request->user_ctx);
    const esp_err_t result = proxy->forward(request);
    if (result != ESP_OK) {
      const char* path = request->uri ? request->uri : "";
      const size_t length = strcspn(path, "?");
      Serial.printf("[HTTPS] request failed: method=%d path=%.*s stage=%s\n",
        int(request->method), int(length < 128 ? length : 128), path, proxy->failureStage());
    }
    return result;
  };
  for (const auto method : {HTTP_GET, HTTP_POST, HTTP_PUT, HTTP_DELETE, HTTP_PATCH, HTTP_OPTIONS, HTTP_HEAD}) {
    route.method = method;
    const esp_err_t route_error = httpd_register_uri_handler(server, &route);
    if (route_error != ESP_OK) {
      Serial.printf("[HTTPS] route registration failed: method=%d %s (0x%08x)\n", int(method), esp_err_to_name(route_error), unsigned(route_error));
      httpd_ssl_stop(server); active_server = nullptr;
      proxy_->~OfeWebTlsProxy(); free(proxy_); proxy_ = nullptr;
      state_ = SocketError; return;
    }
  }
  state_ = Ready;
  Serial.println("OFE_HTTPS:v1;port=443;cert=per-device;");
  Serial.println("[HTTPS] ESP-IDF HTTPS server; persistent HTTP/1.1");
  Serial.printf("[HTTPS] TLS slots=%u\n", Clients);
  Serial.printf("[HTTPS] SDK session tickets: %s; HTTP keepalive enabled\n", config.session_tickets ? "enabled" : "disabled / not supported");
  Serial.printf("[HTTPS] ready https://%s/ SHA256=%s\n", ip.toString().c_str(), fingerprint_);
}
#endif
