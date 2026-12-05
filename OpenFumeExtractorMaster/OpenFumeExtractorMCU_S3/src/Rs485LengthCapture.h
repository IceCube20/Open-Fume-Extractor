#pragma once
#include <freertos/FreeRTOS.h>
#include "bus/Rs485PeripheralBus.h"

// Small MCU-only history. Header addresses are untrusted diagnostic evidence,
// never a module identity or a reason to accept/recover the rejected frame.
class Rs485LengthCapture {
public:
  static constexpr uint8_t CAPACITY = 8;
  static constexpr size_t BYTE_LIMIT = jbc_rs485::MAX_PAYLOAD + 9;
  struct Record {
    uint32_t sequence = 0, observed_ms = 0;
    jbc_rs485::LengthErrorSnapshot detail;
    uint16_t raw_length = 0;
    bool truncated = false, actual_crc_valid = false;
    uint8_t raw[BYTE_LIMIT] = {};
  };
  struct Window { uint32_t sequence; uint8_t count; };
  explicit Rs485LengthCapture(uint32_t sequence = 0) : sequence_(sequence) {}

  void observe(const jbc_rs485::LengthErrorSnapshot& detail, const uint8_t* raw,
               size_t length, uint32_t now) {
    if (!raw || length < 8) return;
    Record next;
    next.detail = detail; next.observed_ms = now;
    next.raw_length = static_cast<uint16_t>(length > BYTE_LIMIT ? BYTE_LIMIT : length);
    next.truncated = length > BYTE_LIMIT;
    memcpy(next.raw, raw, next.raw_length);
    next.actual_crc_valid = !next.truncated &&
      jbc_rs485::crc16_modbus(raw, length - 2) == jbc_rs485::get_u16_le(raw + length - 2);
    portENTER_CRITICAL(&mux_);
    next.sequence = ++sequence_;
    records_[sequence_ % CAPACITY] = next;
    if (count_ < CAPACITY) ++count_;
    portEXIT_CRITICAL(&mux_);
  }
  Window window() const {
    portENTER_CRITICAL(&mux_);
    const Window result{sequence_, count_};
    portEXIT_CRITICAL(&mux_);
    return result;
  }
  bool read(uint32_t sequence, Record& out) const {
    portENTER_CRITICAL(&mux_);
    const bool present = uint32_t(sequence_ - sequence) < count_;
    if (present) out = records_[sequence % CAPACITY];
    portEXIT_CRITICAL(&mux_);
    return present;
  }

  template<class Text>
  void appendJson(Text& json, bool include_records, uint32_t after) const {
    const Window w = window();
    json += ",\"ofe_length_capture\":{\"transport\":\"rs485\",\"encoding\":\"ofe-unescaped-body\",\"sequence\":"; json += w.sequence;
    json += ",\"capacity\":"; json += CAPACITY;
    json += ",\"byte_limit\":"; json += static_cast<unsigned>(BYTE_LIMIT);
    json += ",\"requested\":"; json += include_records ? "true" : "false";
    const uint32_t distance = uint32_t(w.sequence - after);
    const bool cursor_valid = !include_records || distance <= 0x7fffffffUL;
    json += ",\"cursor_valid\":"; json += cursor_valid ? "true" : "false";
    json += ",\"records\":[";
    uint32_t missing = 0;
    bool first = true;
    if (include_records && cursor_valid) {
      const uint32_t available = distance < w.count ? distance : w.count;
      missing = distance - available;
      Record r;
      for (uint32_t i = 0; i < available; ++i) {
        if (!read(w.sequence - available + 1 + i, r)) { ++missing; continue; }
        if (!first) json += ',';
        first = false;
        json += "{\"sequence\":"; json += r.sequence;
        json += ",\"observed_ms\":"; json += r.observed_ms;
        json += ",\"actual_length\":"; json += r.detail.actual_length;
        json += ",\"expected_length\":"; json += r.detail.expected_length;
        json += ",\"header_verified\":false,\"header\":"; appendHeader(json, r.detail.header);
        json += ",\"actual_crc_valid\":"; json += r.actual_crc_valid ? "true" : "false";
        json += ",\"prefix_crc_checked\":"; json += r.detail.first_crc_checked ? "true" : "false";
        json += ",\"prefix_crc_valid\":"; json += r.detail.first_crc_valid ? "true" : "false";
        json += ",\"remaining_length\":"; json += r.detail.remaining_length;
        if (r.detail.second_header_present) {
          json += ",\"second_header\":"; appendHeader(json, r.detail.second_header);
          json += ",\"second_expected_length\":"; json += r.detail.second_expected_length;
          json += ",\"second_crc_checked\":"; json += r.detail.second_crc_checked ? "true" : "false";
          json += ",\"second_crc_valid\":"; json += r.detail.second_crc_valid ? "true" : "false";
        }
        json += ",\"raw_length\":"; json += r.raw_length;
        json += ",\"raw_truncated\":"; json += r.truncated ? "true" : "false";
        json += ",\"raw_hex\":\"";
        static const char hex[] = "0123456789ABCDEF";
        for (uint16_t b = 0; b < r.raw_length; ++b) {
          json += hex[r.raw[b] >> 4]; json += hex[r.raw[b] & 15];
        }
        json += "\"}";
      }
    }
    json += "],\"missing\":"; json += missing; json += '}';
  }

private:
  template<class Text>
  static void appendHeader(Text& json, const uint8_t* h) {
    json += "{\"version\":"; json += h[0];
    json += ",\"dst\":"; json += h[1];
    json += ",\"src\":"; json += h[2];
    json += ",\"seq\":"; json += h[3];
    json += ",\"cmd\":"; json += h[4];
    json += ",\"len\":"; json += h[5]; json += '}';
  }
  static_assert((CAPACITY & (CAPACITY - 1)) == 0, "Sequence-wrap indexing requires a power of two");
  mutable portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
  Record records_[CAPACITY];
  uint32_t sequence_ = 0;
  uint8_t count_ = 0;
};
