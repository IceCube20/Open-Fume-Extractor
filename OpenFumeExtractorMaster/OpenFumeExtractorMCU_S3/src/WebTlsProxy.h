#pragma once
#include "WebTlsConfig.h"
#include <esp_http_client.h>
#include <esp_http_server.h>
#include <lwip/sockets.h>
#include <lwip/tcp.h>
#include <atomic>
#include <limits.h>
#include <initializer_list>
#include <stdio.h>
#include <string.h>
#include <strings.h>

// SDK parsers handle both HTTP sides. Only the external connection persists;
// every request still passes through the existing authenticated MCU routes.
class OfeWebTlsProxy {
public:
  std::atomic<uint32_t> requests{0}, errors{0}, uploaded{0}, downloaded{0};
  bool begin() {
    esp_http_client_config_t config = {};
    snprintf(url_, sizeof(url_), "http://127.0.0.1:%u/", OFE_WEB_INTERNAL_PORT);
    config.url = url_;
    config.timeout_ms = 3000;
    config.buffer_size = 2048;
    config.buffer_size_tx = 8192;
    config.disable_auto_redirect = true;
    config.max_authorization_retries = -1;
    config.event_handler = onEvent;
    config.user_data = this;
    client_ = esp_http_client_init(&config);
    return client_ != nullptr;
  }
  ~OfeWebTlsProxy() { if (client_) esp_http_client_cleanup(client_); }

  esp_err_t forward(httpd_req_t* req) {
    ++requests;
    header_count_ = pool_used_ = 0; header_error_ = false;
    failure_stage_ = "none";
    esp_http_client_method_t method;
    switch (req->method) {
      case HTTP_GET: method = HTTP_METHOD_GET; break;
      case HTTP_POST: method = HTTP_METHOD_POST; break;
      case HTTP_PUT: method = HTTP_METHOD_PUT; break;
      case HTTP_DELETE: method = HTTP_METHOD_DELETE; break;
      case HTTP_PATCH: method = HTTP_METHOD_PATCH; break;
      case HTTP_OPTIONS: method = HTTP_METHOD_OPTIONS; break;
      case HTTP_HEAD: method = HTTP_METHOD_HEAD; break;
      default: return reject(req, "405 Method Not Allowed", "unsupported method");
    }
    if (req->content_len > INT_MAX)
      return reject(req, "413 Content Too Large", "request exceeds SDK streaming length limit");
    if (!req->uri || req->uri[0] != '/' || strlen(req->uri) > 2048 ||
        strpbrk(req->uri, "\r\n#") ||
        httpd_req_get_hdr_value_len(req, "Transfer-Encoding"))
      return reject(req, "400 Bad Request", "unsupported request framing");
    snprintf(url_, sizeof(url_), "http://127.0.0.1:%u%s", OFE_WEB_INTERNAL_PORT, req->uri);
    if (esp_http_client_set_url(client_, url_) != ESP_OK ||
        esp_http_client_set_method(client_, method) != ESP_OK)
      return reject(req, "502 Bad Gateway", "backend setup failed");
    const size_t path_length = strcspn(req->uri, "?");
    const bool transfer = !strncmp(req->uri, "/update/", 8) || !strncmp(req->uri, "/usb/", 5) ||
      (path_length == 14 && !strncmp(req->uri, "/config/import", 14));
    if (esp_http_client_set_timeout_ms(client_, transfer ? 30000 : 3000) != ESP_OK)
      return reject(req, "502 Bad Gateway", "backend timeout setup failed");

    // Never retain credentials, CSRF or Origin when the next caller omits them.
    for (const char* name : RequestHeaders) esp_http_client_delete_header(client_, name);
    if (esp_http_client_set_header(client_, "Connection", "close") != ESP_OK)
      return reject(req, "502 Bad Gateway", "backend header failed");
    for (const char* name : RequestHeaders) {
      const size_t size = httpd_req_get_hdr_value_len(req, name);
      if (!size) {
        if (!strcasecmp(name, "Host")) return reject(req, "400 Bad Request", "Host required");
        continue;
      }
      if (size >= sizeof(header_) || httpd_req_get_hdr_value_str(req, name, header_, sizeof(header_)) != ESP_OK ||
          strpbrk(header_, "\r\n")) return reject(req, "431 Request Header Fields Too Large", "invalid header");
      if (esp_http_client_set_header(client_, name, header_) != ESP_OK)
        return reject(req, "502 Bad Gateway", "backend header failed");
    }
    if (esp_http_client_open(client_, int(req->content_len)) != ESP_OK)
      return reject(req, "502 Bad Gateway", "backend unavailable");
    const int fd = esp_http_client_get_socket(client_);
    const int no_delay = 1;
    if (fd >= 0) setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &no_delay, sizeof(no_delay));
    size_t remaining = req->content_len;
    while (remaining) {
      const size_t wanted = remaining < sizeof(buffer_) ? remaining : sizeof(buffer_);
      const int count = httpd_req_recv(req, buffer_, wanted);
      if (count <= 0 || size_t(count) > wanted) return reject(req, "408 Request Timeout", "upload interrupted");
      size_t sent = 0;
      while (sent < size_t(count)) {
        const int written = esp_http_client_write(client_, buffer_ + sent, count - int(sent));
        if (written <= 0 || size_t(written) > size_t(count) - sent)
          return reject(req, "502 Bad Gateway", "backend write failed");
        sent += size_t(written);
      }
      remaining -= size_t(count); uploaded.fetch_add(uint32_t(count));
    }
    if (esp_http_client_fetch_headers(client_) < 0 || header_error_)
      return reject(req, "502 Bad Gateway", "invalid backend response");
    const int status = esp_http_client_get_status_code(client_);
    if (status < 200 || status > 599) return reject(req, "502 Bad Gateway", "invalid backend status");
    snprintf(status_, sizeof(status_), "%d Response", status);
    if (httpd_resp_set_status(req, status_) != ESP_OK) return failed("response status");
    for (size_t i = 0; i < header_count_; ++i) {
      const char* name = pool_ + headers_[i].name;
      const char* value = pool_ + headers_[i].value;
      const esp_err_t result = !strcasecmp(name, "Content-Type")
        ? httpd_resp_set_type(req, value) : httpd_resp_set_hdr(req, name, value);
      if (result != ESP_OK) return failed("response headers");
    }
    if (req->method == HTTP_HEAD || status == 204 || status == 304) {
      esp_http_client_close(client_);
      const esp_err_t result = httpd_resp_send(req, nullptr, 0);
      return result == ESP_OK ? result : failed("empty response end");
    }
    for (;;) {
      const int count = esp_http_client_read(client_, buffer_, sizeof(buffer_));
      if (count < 0 || size_t(count) > sizeof(buffer_)) return failed("backend response read");
      if (!count) {
        if (!esp_http_client_is_complete_data_received(client_)) return failed("backend response truncated");
        break;
      }
      if (httpd_resp_send_chunk(req, buffer_, count) != ESP_OK) return failed("TLS response write");
      downloaded.fetch_add(uint32_t(count));
    }
    esp_http_client_close(client_);
    const esp_err_t result = httpd_resp_send_chunk(req, nullptr, 0);
    return result == ESP_OK ? result : failed("TLS response end");
  }

  const char* failureStage() const { return failure_stage_; }
private:
  inline static constexpr const char* RequestHeaders[] = {
    "Host", "Authorization", "Origin", "Referer", "X-CSRF-Token", "Content-Type",
    "Cookie", "If-None-Match", "If-Modified-Since", "Accept", "Accept-Encoding", "Range"
  };
  esp_http_client_handle_t client_ = nullptr;
  char buffer_[2048] = {}, header_[2048] = {}, url_[2112] = {}, status_[32] = {};
  char pool_[8192] = {};
  struct Header { uint16_t name, value; } headers_[16] = {};
  size_t header_count_ = 0, pool_used_ = 0;
  bool header_error_ = false;
  const char* failure_stage_ = "none";

  static bool hopHeader(const char* name) {
    for (const char* field : {"Connection", "Content-Length", "Transfer-Encoding", "Keep-Alive",
                            "Proxy-Connection", "Trailer", "TE", "Upgrade"})
      if (!strcasecmp(name, field)) return true;
    return false;
  }
  static esp_err_t onEvent(esp_http_client_event_t* event) {
    if (event->event_id != HTTP_EVENT_ON_HEADER) return ESP_OK;
    auto& self = *static_cast<OfeWebTlsProxy*>(event->user_data);
    const char* name = event->header_key;
    const char* value = event->header_value;
    if (!name || !value) { self.header_error_ = true; return ESP_FAIL; }
    if (hopHeader(name)) return ESP_OK;
    const size_t a = strlen(name) + 1, b = strlen(value) + 1;
    if (self.header_count_ == 16 || a > 128 || b > 4096 || a + b > sizeof(self.pool_) - self.pool_used_ ||
        strpbrk(name, "\r\n") || strpbrk(value, "\r\n")) {
      self.header_error_ = true; return ESP_FAIL;
    }
    auto& header = self.headers_[self.header_count_++];
    header.name = uint16_t(self.pool_used_);
    memcpy(self.pool_ + self.pool_used_, name, a); self.pool_used_ += a;
    header.value = uint16_t(self.pool_used_);
    memcpy(self.pool_ + self.pool_used_, value, b); self.pool_used_ += b;
    return ESP_OK;
  }
  esp_err_t failed(const char* stage) { failure_stage_ = stage; ++errors; esp_http_client_close(client_); return ESP_FAIL; }
  esp_err_t reject(httpd_req_t* req, const char* status, const char* text) {
    failed(text);
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "text/plain");
    httpd_resp_set_hdr(req, "Connection", "close");
    httpd_resp_send(req, text, strlen(text));
    return ESP_FAIL;
  }
};
