#include "Rs485PeripheralBus.h"

#if defined(ESP32)
#include <Esp.h>
#endif

namespace jbc_rs485 {
static uint32_t discovery_now_ms() {
#if OFE_HAS_ESP_TIMER
  return uint32_t(uint64_t(esp_timer_get_time()) / 1000ULL);
#elif defined(ARDUINO)
  return millis();
#else
  return 0;
#endif
}

uint16_t crc16_modbus(const uint8_t* data, size_t len) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < len; ++i) {
    crc ^= data[i];
    for (uint8_t b = 0; b < 8; ++b) {
      if (crc & 1) crc = (crc >> 1) ^ 0xA001;
      else crc >>= 1;
    }
  }
  return crc;
}

uint64_t esp_uid64() {
#if defined(ESP32)
  return ESP.getEfuseMac();
#else
  return 0;
#endif
}

void put_u16_le(uint8_t* p, uint16_t v) {
  p[0] = (uint8_t)(v & 0xFF);
  p[1] = (uint8_t)(v >> 8);
}

void put_u32_le(uint8_t* p, uint32_t v) {
  p[0] = (uint8_t)(v & 0xFF);
  p[1] = (uint8_t)(v >> 8);
  p[2] = (uint8_t)(v >> 16);
  p[3] = (uint8_t)(v >> 24);
}

void put_u64_le(uint8_t* p, uint64_t v) {
  for (uint8_t i = 0; i < 8; ++i) p[i] = (uint8_t)(v >> (8 * i));
}

uint16_t get_u16_le(const uint8_t* p) {
  return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

uint32_t get_u32_le(const uint8_t* p) {
  return (uint32_t)p[0] |
         ((uint32_t)p[1] << 8) |
         ((uint32_t)p[2] << 16) |
         ((uint32_t)p[3] << 24);
}

uint64_t get_u64_le(const uint8_t* p) {
  uint64_t v = 0;
  for (uint8_t i = 0; i < 8; ++i) v |= ((uint64_t)p[i] << (8 * i));
  return v;
}

void Parser::reset() {
  len_ = 0;
  in_frame_ = false;
  escaped_ = false;
}

void Parser::resetStats() {
  stats_ = BusStats();
  last_length_error_ = LengthErrorSnapshot();
  last_version_error_ = VersionErrorSnapshot();
}

bool Parser::input(uint8_t byte, Frame& out) {
  if (byte == SOF) {
    if (in_frame_ && len_ > 0) {
      const bool ok = decodeBuffer(out);
      len_ = 0;
      escaped_ = false;
      in_frame_ = true;
      return ok;
    }
    in_frame_ = true;
    len_ = 0;
    escaped_ = false;
    return false;
  }

  if (!in_frame_) return false;

  if (escaped_) {
    if (byte == ESC_SOF) byte = SOF;
    else if (byte == ESC_ESC) byte = ESC;
    else {
      stats_.escape_errors++;
      reset();
      return false;
    }
    escaped_ = false;
  } else if (byte == ESC) {
    escaped_ = true;
    return false;
  }

  if (len_ >= sizeof(buf_)) {
    stats_.overflow_errors++;
    reset();
    return false;
  }
  buf_[len_++] = byte;
  return false;
}

bool Parser::decodeBuffer(Frame& out) {
  if (len_ < 8) {
    stats_.short_frames++;
    return false;
  }
  if (buf_[0] != PROTOCOL_VERSION) {
    stats_.bad_version++;
    last_version_error_.actual_length = (uint16_t)len_;
    memcpy(last_version_error_.header, buf_, sizeof(last_version_error_.header));
    return false;
  }

  const uint8_t payload_len = buf_[5];
  const size_t expected = (size_t)6 + payload_len + 2;
  if (payload_len > MAX_PAYLOAD || len_ != expected) {
    stats_.bad_length++;
    last_length_error_ = LengthErrorSnapshot();
    last_length_error_.actual_length = (uint16_t)len_;
    last_length_error_.expected_length = (uint16_t)expected;
    memcpy(last_length_error_.header, buf_, sizeof(last_length_error_.header));
    // Inspect possible joined contents for diagnostics only; never recover them.
    if (payload_len <= MAX_PAYLOAD && expected <= len_) {
      last_length_error_.first_crc_checked = true;
      last_length_error_.first_crc_valid =
          crc16_modbus(buf_, expected - 2) == get_u16_le(buf_ + expected - 2);
      const size_t remaining = len_ - expected;
      last_length_error_.remaining_length = (uint16_t)remaining;
      if (remaining >= sizeof(last_length_error_.second_header)) {
        last_length_error_.second_header_present = true;
        memcpy(last_length_error_.second_header, buf_ + expected,
               sizeof(last_length_error_.second_header));
        const uint8_t second_payload = buf_[expected + 5];
        const size_t second_expected = (size_t)second_payload + 8;
        last_length_error_.second_expected_length = (uint16_t)second_expected;
        if (second_payload <= MAX_PAYLOAD && remaining == second_expected) {
          last_length_error_.second_crc_checked = true;
          last_length_error_.second_crc_valid =
              crc16_modbus(buf_ + expected, remaining - 2) ==
              get_u16_le(buf_ + len_ - 2);
        }
      }
    }
    // Optional observer sees rejected physical bytes only; it must not send or
    // retain this parser-owned buffer. Valid traffic has no observer work.
    if (length_error_callback_)
      length_error_callback_(length_error_context_, last_length_error_, buf_, len_);
    return false;
  }

  const uint16_t rx_crc = get_u16_le(buf_ + 6 + payload_len);
  const uint16_t calc_crc = crc16_modbus(buf_, 6 + payload_len);
  if (rx_crc != calc_crc) {
    stats_.crc_errors++;
    return false;
  }

  stats_.rx_frames++;
  out.dst = buf_[1];
  out.src = buf_[2];
  out.seq = buf_[3];
  out.cmd = buf_[4];
  out.len = payload_len;
  if (payload_len) memcpy(out.payload, buf_ + 6, payload_len);
  return true;
}

void Link::send(const Frame& frame) {
  if (frame.len > MAX_PAYLOAD) { parser_.countOverflow(); return; }
  if (uidDiscoveryResponse(frame) || legacyDiscoveryResponse(frame)) { sendPhysical(frame); return; }
  if (send_route_ && send_route_(context_, frame)) { tx_network_ = true; return; }
  sendPhysical(frame);
}

bool Link::trySendNetwork(const Frame& frame) {
  tx_network_ = false;
  if (frame.len > MAX_PAYLOAD) { parser_.countOverflow(); return false; }
  if (uidDiscoveryResponse(frame) || legacyDiscoveryResponse(frame) || !send_route_) return false;
  tx_network_ = send_route_(context_, frame);
  return tx_network_;
}

void Link::sendPhysical(const Frame& frame) {
  tx_network_ = false;
  uint8_t command = frame.cmd;
  if (uidDiscoveryResponse(frame)) {
    discovery_pending_ = false;
    if (discovery_seen_session_ == discovery_pending_session_ ||
        uint32_t(discovery_now_ms() - discovery_pending_at_) > discovery_reply_lifetime_ms_) return;
    command = CMD_DISCOVER_UID | 0x80;
  } else if (legacyDiscoveryResponse(frame)) {
    legacy_discovery_pending_ = false;
    if (uint32_t(discovery_now_ms() - discovery_pending_at_) > discovery_reply_lifetime_ms_) return;
  } else if (discovery_uid_ &&
             (frame.cmd == (CMD_DISCOVER_MODULES | 0x80) || frame.cmd == (CMD_DISCOVER_UID | 0x80))) {
    // A peripheral never owns an unsolicited physical discovery transmit slot.
    return;
  }
  if (frame.len > MAX_PAYLOAD) {
    parser_.countOverflow();
    return;
  }
  // Guard only the physical path, including a failed network-route fallback.
  if (physical_send_guard_) physical_send_guard_(physical_guard_context_);
  tx_network_ = false;
  uint8_t raw[2 * (MAX_PAYLOAD + 8) + 2];
  size_t n = 0;
  raw[n++] = PROTOCOL_VERSION;
  raw[n++] = frame.dst;
  raw[n++] = frame.src;
  raw[n++] = frame.seq;
  raw[n++] = command;
  raw[n++] = frame.len;
  if (frame.len) {
    memcpy(raw + n, frame.payload, frame.len);
    n += frame.len;
  }
  const uint16_t crc = crc16_modbus(raw, n);
  raw[n++] = (uint8_t)(crc & 0xFF);
  raw[n++] = (uint8_t)(crc >> 8);

  // Expand backwards in place so escaping needs only one bounded stack buffer.
  size_t begin = sizeof(raw);
  raw[--begin] = SOF;
  while (n) {
    const uint8_t byte = raw[--n];
    if (byte == SOF || byte == ESC) {
      raw[--begin] = byte == SOF ? ESC_SOF : ESC_ESC;
      raw[--begin] = ESC;
    } else {
      raw[--begin] = byte;
    }
  }
  raw[--begin] = SOF;
  stream_.write(raw + begin, sizeof(raw) - begin);
  stream_.flush();
  parser_.countTxFrame();
  if (activity_cb_) activity_cb_();
}

void Link::sendWakePreamble(uint8_t bytes) {
  if (physical_send_guard_) physical_send_guard_(physical_guard_context_);
  tx_network_ = false;
  if (bytes < 4) bytes = 4;
  while (bytes--) stream_.write((uint8_t)0x55);
  stream_.flush();
  if (activity_cb_) activity_cb_();
}

bool Link::poll(Frame& out) {
  // Keep callers cooperative. A noisy/bursty bus must not monopolize the CPU
  // until the UART FIFO is empty; parser state is preserved across calls.
  uint16_t budget = 256;
  while (budget-- && stream_.available()) {
    if (parser_.input((uint8_t)stream_.read(), out)) {
      rx_network_ = false;
      const bool filtered = serial_filter_ && !serial_filter_(context_, out);
      last_physical_frame_ = {out.dst, out.src, out.seq, out.cmd, out.len, filtered};
      if (filtered) continue;
      if (activity_cb_) activity_cb_();
      if (discovery_uid_) {
        // Any subsequent MCU frame ends the previous response grant.
        if (out.src == ADDR_MASTER) discovery_pending_ = legacy_discovery_pending_ = false;
        if (out.cmd == CMD_DISCOVER_UID && handleUidDiscovery(out)) continue;
        else if (last_physical_frame_.cmd == CMD_DISCOVER_MODULES && out.src == ADDR_MASTER &&
                 out.dst == ADDR_BROADCAST) {
          if (out.len == 6 && out.payload[1] == UID_DISCOVERY_LEGACY_MARKER &&
              discovery_seen_session_ && get_u32_le(out.payload + 2) == discovery_seen_session_) continue;
          if (!(out.len <= 1 || (out.len == 6 && out.payload[1] == UID_DISCOVERY_LEGACY_MARKER))) continue;
          legacy_discovery_pending_ = true;
          discovery_seq_ = out.seq;
          discovery_pending_at_ = discovery_now_ms();
          discovery_reply_lifetime_ms_ = UID_DISCOVERY_REPLY_LIFETIME_MS;
        }
      }
      return true;
    }
  }
  if (poll_route_ && poll_route_(context_, out)) { rx_network_ = true; return true; }
  return false;
}

bool Link::handleUidDiscovery(Frame& frame) {
  // V1 ACK/QUERY remain compatible. V2 QUERY adds the fixed short join window.
  // Consume malformed/foreign discovery control, never pass it to local IO.
  if (frame.src != ADDR_MASTER || frame.dst != ADDR_BROADCAST ||
      frame.len < 6 || (frame.payload[0] != 1 && frame.payload[0] != 2)) return true;
  const uint32_t session = get_u32_le(frame.payload + 2);
  if (!session) return true;
  if (frame.payload[1] == 0) {
    if (frame.payload[0] == 1 && frame.len == 14 && get_u64_le(frame.payload + 6) == discovery_uid_)
      discovery_seen_session_ = session;
    return true;
  }
  const bool short_window = frame.payload[0] == 2 && frame.len == 17 &&
      frame.payload[16] == UID_DISCOVERY_JOIN_WINDOW_MS;
  if (frame.payload[1] != 1 ||
      !((frame.payload[0] == 1 && frame.len == 16) || short_window) ||
      discovery_seen_session_ == session) return true;
  const uint8_t bits = frame.payload[6];
  if (bits > 64) return true;
  const uint64_t prefix = get_u64_le(frame.payload + 7);
  const uint64_t mask = bits == 64 ? UINT64_MAX : (uint64_t(1) << bits) - 1;
  if ((prefix & ~mask) || (discovery_uid_ & mask) != prefix) return true;
  discovery_pending_session_ = session;
  discovery_seq_ = frame.seq;
  discovery_pending_ = true;
  discovery_pending_at_ = discovery_now_ms();
  discovery_reply_lifetime_ms_ = short_window ?
      UID_DISCOVERY_JOIN_WINDOW_MS - UID_DISCOVERY_REPLY_MARGIN_MS : UID_DISCOVERY_REPLY_LIFETIME_MS;
  // Reuse each module's existing deferred handler, OTA guard and reply builder.
  // Only the physical command byte is changed back to 0xA6 when it sends.
  const uint8_t round = frame.payload[15];
  frame.cmd = CMD_DISCOVER_MODULES;
  frame.len = short_window ? 2 : 1;
  frame.payload[0] = round;
  if (short_window) frame.payload[1] = UID_DISCOVERY_JOIN_WINDOW_MS;
  return false;
}

} // namespace jbc_rs485
