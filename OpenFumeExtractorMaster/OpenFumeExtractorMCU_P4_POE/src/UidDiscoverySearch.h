#pragma once
#include "bus/Rs485PeripheralBus.h"

// Bounded, iterative LSB-prefix walk. No allocations and no electrical collision
// recovery: rejected frames remain rejected. Quiet branches are tried twice.
template<uint8_t Capacity>
class UidDiscoverySearch {
public:
  struct Item { uint64_t uid; uint32_t caps; uint8_t addr, type; };
  static constexpr uint16_t QUERY_LIMIT = 256;
  void begin(uint32_t session, bool short_windows = false) {
    session_ = session ? session : 1;
    short_windows_ = short_windows;
    size_ = 1; stack_[0] = Prefix{};
    count_ = acked_ = 0; queries_ = 0;
    waiting_ = limited_ = evidence_ = false;
    retry_ack_uid_ = 0;
  }
  void cancel() { size_ = 0; waiting_ = false; acked_ = count_; retry_ack_uid_ = 0; }
  bool active() const { return waiting_ || size_ || acked_ < count_ || retry_ack_uid_; }
  bool waiting() const { return waiting_; }
  bool limited() const { return limited_; }
  uint8_t count() const { return count_; }
  const Item& item(uint8_t i) const { return found_[i]; }
  uint32_t session() const { return session_; }
  static void makeAck(jbc_rs485::Frame& req, uint32_t session, uint64_t uid, uint8_t seq) {
    req.dst = jbc_rs485::ADDR_BROADCAST; req.src = jbc_rs485::ADDR_MASTER;
    req.seq = seq; req.cmd = jbc_rs485::CMD_DISCOVER_UID; req.len = 14;
    req.payload[0] = 1; req.payload[1] = 0;
    jbc_rs485::put_u32_le(req.payload + 2, session);
    jbc_rs485::put_u64_le(req.payload + 6, uid);
  }
  bool nextAck(jbc_rs485::Frame& req, uint8_t seq) {
    if (!waiting_ && retry_ack_uid_) {
      makeAck(req, session_, retry_ack_uid_, seq); retry_ack_uid_ = 0; return true;
    }
    if (waiting_ || acked_ == count_) return false;
    makeAck(req, session_, found_[acked_++].uid, seq);
    return true;
  }
  bool nextQuery(jbc_rs485::Frame& req, uint8_t seq) {
    if (waiting_ || acked_ != count_ || retry_ack_uid_ || !size_) return false;
    if (queries_ == QUERY_LIMIT) { limited_ = true; size_ = 0; return false; }
    current_ = stack_[--size_]; ++queries_;
    waiting_ = true; evidence_ = false; seq_ = seq;
    req.dst = jbc_rs485::ADDR_BROADCAST; req.src = jbc_rs485::ADDR_MASTER;
    req.seq = seq; req.cmd = jbc_rs485::CMD_DISCOVER_UID; req.len = short_windows_ ? 17 : 16;
    req.payload[0] = short_windows_ ? 2 : 1; req.payload[1] = 1;
    jbc_rs485::put_u32_le(req.payload + 2, session_);
    req.payload[6] = current_.bits;
    jbc_rs485::put_u64_le(req.payload + 7, current_.value);
    req.payload[15] = uint8_t(seq + current_.attempt);
    if (short_windows_) req.payload[16] = jbc_rs485::UID_DISCOVERY_JOIN_WINDOW_MS;
    return true;
  }
  bool observe(const jbc_rs485::Frame& response) {
    using namespace jbc_rs485;
    if (!waiting_ || response.cmd != (CMD_DISCOVER_UID | 0x80) ||
        response.dst != ADDR_MASTER || response.seq != seq_ || response.len != 18 ||
        response.payload[0] != STATUS_OK) return false;
    const uint64_t uid = get_u64_le(response.payload + 2);
    const uint64_t mask = current_.bits == 64 ? UINT64_MAX : (uint64_t(1) << current_.bits) - 1;
    const uint8_t addr = response.payload[10], type = response.payload[1];
    if (!uid || (uid & mask) != current_.value || addr < 0x10 || addr > ADDR_FACTORY ||
        response.src != addr || !type || type > MODULE_JBC_USB || type == MODULE_SENSOR_RESERVED) return false;
    evidence_ = true;
    for (uint8_t i = 0; i < count_; ++i) if (found_[i].uid == uid) { retry_ack_uid_ = uid; return true; }
    if (count_ == Capacity) { limited_ = true; return false; }
    found_[count_++] = Item{uid, get_u32_le(response.payload + 14), addr, type};
    return true;
  }
  void completeWindow(bool parser_error) {
    if (!waiting_) return;
    waiting_ = false;
    if (limited_) { size_ = 0; return; }
    if (parser_error) {
      if (current_.bits < 64) {
        Prefix one{current_.value | (uint64_t(1) << current_.bits), uint8_t(current_.bits + 1), 0};
        Prefix zero{current_.value, uint8_t(current_.bits + 1), 0};
        stack_[size_++] = one; stack_[size_++] = zero;
      } else if (parser_error) limited_ = true;
    } else if (evidence_) {
      // ACKed UIDs now stay silent. Check this same group again for a reply
      // hidden by capture dominance, without splitting already quiet children.
      current_.attempt = 0; stack_[size_++] = current_;
    } else if (!short_windows_ && current_.attempt == 0) {
      current_.attempt = 1; stack_[size_++] = current_;
    }
  }
private:
  struct Prefix { uint64_t value = 0; uint8_t bits = 0, attempt = 0; };
  Prefix stack_[65], current_;
  Item found_[Capacity];
  uint32_t session_ = 0;
  uint64_t retry_ack_uid_ = 0;
  uint16_t queries_ = 0;
  uint8_t size_ = 0, count_ = 0, acked_ = 0, seq_ = 0;
  bool waiting_ = false, limited_ = false, evidence_ = false;
  bool short_windows_ = false;
};
