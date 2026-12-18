#include <algorithm>
#include <cassert>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static bool reserve_ok = true;
class String {
 public:
  String(const char* s = "") : value_(s) {}
  String(const std::string& s) : value_(s) {}
  bool reserve(size_t) { return reserve_ok; }
  int length() const { return int(value_.length()); }
  const char* c_str() const { return value_.c_str(); }
  char operator[](size_t i) const { return value_[i]; }
  String& operator+=(char c) { value_ += c; return *this; }
  String operator+(const char* s) const { return value_ + s; }
  bool operator==(const char* s) const { return value_ == s; }
  bool startsWith(const String& s) const { return value_.compare(0, s.value_.size(), s.value_) == 0; }
  int indexOf(char c, size_t start) const {
    const auto at = value_.find(c, start); return at == std::string::npos ? -1 : int(at);
  }
  String substring(size_t start, size_t end) const { return value_.substr(start, end - start); }
  String substring(size_t start) const { return value_.substr(start); }
  void trim() {
    const auto first = value_.find_first_not_of(" \t\r\n");
    value_ = first == std::string::npos ? "" : value_.substr(first, value_.find_last_not_of(" \t\r\n") - first + 1);
  }
  void toUpperCase() { for (char& c : value_) c = char(std::toupper(static_cast<unsigned char>(c))); }
 private:
  std::string value_;
};

struct Frame { uint8_t len = 0; uint8_t payload[192]{}; };
enum { MAX_PAYLOAD = 192, STATUS_OK, STATUS_BAD_LEN, STATUS_BAD_VALUE, STATUS_BUSY };
enum { SERIAL_8N1 = 1, SERIAL_8E1, SERIAL_8O1, SERIAL_7E1 };
static char profile_name[32] = "Original", station_name[32] = "Station", protocol_name[16] = "ASCII";
static char checksum_name[24] = "NONE", frame_name[5] = "8N1";
static uint32_t local_baud = 9600, local_serial_config = SERIAL_8N1;
static bool descriptor_dirty = false;
static int response, saves, restarts;
static void send_status_response(const Frame&, int status) { response = status; }
static void save_profile_config() { ++saves; }
static void restart_local_uart() { ++restarts; }
static bool valid_checksum_name(const char* s) { return !strcmp(s, "NONE") || !strcmp(s, "CRC16_MODBUS_LE"); }
#ifdef UNIVERSAL
static char line_end_name[8] = "CR";
static bool valid_line_end(const char* s) { return !strcmp(s, "NONE") || !strcmp(s, "CR") || !strcmp(s, "LF") || !strcmp(s, "CRLF"); }
#else
static uint8_t modbus_slave = 1;
static uint16_t default_poll_ms = 500;
#endif

static uint32_t now_ms = 100;
static uint32_t millis() { return now_ms; }
static uint8_t rx_packet[192]{};
static size_t rx_packet_len = 0;
static uint32_t rx_packet_last_ms = 0;
static unsigned updates = 0;
static std::vector<uint8_t> flushed, consumed;
struct FakeUart {
  std::vector<uint8_t> bytes;
  size_t offset = 0;
  unsigned reads = 0;
  uint32_t per_read_ms = 0;
  bool endless = false, fail_read = false;
  int available() const { return endless || offset < bytes.size(); }
  int read() {
    assert(reads < 256); // The old unbounded loop fails instead of hanging the test.
    ++reads;
    if (fail_read) return -1;
    now_ms += per_read_ms;
    const uint8_t c = endless ? uint8_t(offset++) : bytes[offset++];
    consumed.push_back(c); return c;
  }
} LOCAL;
static void local_flush_rx_packet() {
  flushed.insert(flushed.end(), rx_packet, rx_packet + rx_packet_len); rx_packet_len = 0;
}
static uint32_t local_rx_idle_gap_ms() { return 5; }
static void update_local_fault_state() { ++updates; }
#ifdef UNIVERSAL
enum { BINARY_FRAME_IDLE, BINARY_FRAME_FIXED };
static bool binary = false;
static unsigned binary_mode = BINARY_FRAME_IDLE;
static bool is_binary_protocol() { return binary; }
static unsigned active_binary_frame_mode() { return binary_mode; }
static void binary_feed_byte(uint8_t c) {
  rx_packet[rx_packet_len++] = c;
  rx_packet_last_ms = millis();
  if (rx_packet_len == sizeof(rx_packet) || (binary_mode == BINARY_FRAME_FIXED && rx_packet_len == 3)) local_flush_rx_packet();
}
#endif
#include "handlers.inc.h"

static std::string settings() {
  std::string result = std::string(profile_name) + "|" + station_name + "|" + protocol_name + "|" + checksum_name + "|" + frame_name;
  result += "|" + std::to_string(local_baud) + "|" + std::to_string(local_serial_config);
#ifdef UNIVERSAL
  result += std::string("|") + line_end_name;
#else
  result += "|" + std::to_string(modbus_slave) + "|" + std::to_string(default_poll_ms);
#endif
  return result;
}
static void configure(const std::string& text) {
  assert(text.size() < MAX_PAYLOAD);
  Frame request; request.len = uint8_t(text.size()); memcpy(request.payload, text.data(), text.size());
  response = -1; handle_save_config(request);
}
static void test_settings() {
  const auto original = settings();
  const std::string prefix = "profile=Changed\nstation=New\nprotocol=BINARY\n";
  for (const char* bad : {"checksum=NOPE", "checksum=CRC16_MODBUS_LE\nframe=BAD",
                          "checksum=CRC16_MODBUS_LE\nframe=8E1\nbaud=299",
                          "frame=8E1\nbaud=9600garbage", "baud=4294967596", "baud=-9600"}) {
    configure(prefix + bad);
    assert(response == STATUS_BAD_VALUE && settings() == original);
    assert(!saves && !restarts && !descriptor_dirty);
  }
#ifdef UNIVERSAL
  configure(prefix + "checksum=CRC16_MODBUS_LE\nline_end=BAD");
  assert(response == STATUS_BAD_VALUE && settings() == original);
#else
  for (const char* bad : {"slave=0", "slave=248", "slave=1x", "slave=-1", "poll_ms=nope", "poll_ms=-1"}) {
    configure(prefix + "checksum=CRC16_MODBUS_LE\nframe=8E1\nbaud=115200\n" + bad);
    assert(response == STATUS_BAD_VALUE && settings() == original && !saves && !restarts);
  }
#endif
  reserve_ok = false; configure("baud=115200"); reserve_ok = true;
  assert(response == STATUS_BUSY && settings() == original && !saves && !restarts);
  configure(prefix + "checksum=CRC16_MODBUS_LE\nframe=8E1\nbaud=115200");
  assert(response == STATUS_OK && local_baud == 115200 && local_serial_config == SERIAL_8E1);
  assert(!strcmp(profile_name, "Changed") && !strcmp(station_name, "New") && !strcmp(protocol_name, "BINARY"));
  assert(!strcmp(checksum_name, "CRC16_MODBUS_LE") && saves == 1 && restarts == 1 && descriptor_dirty);
  const auto updated = settings(); configure("profile=\nframe=\nbaud=\n");
  assert(response == STATUS_OK && settings() == updated);
#ifndef UNIVERSAL
  configure("slave_id=247\npoll_ms=1");
  assert(response == STATUS_OK && modbus_slave == 247 && default_poll_ms == 100);
  configure("poll_ms=60001"); assert(response == STATUS_OK && default_poll_ms == 60000);
#endif
}
static void reset_uart() {
  LOCAL = {}; rx_packet_len = 0; rx_packet_last_ms = 0; now_ms = 100; updates = 0;
  consumed.clear(); flushed.clear();
}
static void test_rx() {
  reset_uart(); LOCAL.endless = true; LOCAL.per_read_ms = 10;
  localBusPoll();
  assert(LOCAL.reads == 256 && updates == 1 && rx_packet_len == 64 && flushed.size() == 192);
  LOCAL.reads = 0; localBusPoll(); assert(LOCAL.reads == 256 && updates == 2);
  LOCAL.endless = false; LOCAL.reads = 0; now_ms += 10; localBusPoll();
  assert(!rx_packet_len && flushed == consumed);

  reset_uart(); LOCAL.bytes.resize(1000);
  for (size_t i = 0; i < LOCAL.bytes.size(); ++i) LOCAL.bytes[i] = uint8_t(i);
  unsigned batches = 0;
  while (LOCAL.available()) { LOCAL.reads = 0; localBusPoll(); ++batches; assert(LOCAL.reads <= 256); }
  assert(batches == 4 && rx_packet_len == 40);
  now_ms += 6; localBusPoll(); assert(flushed == LOCAL.bytes && !rx_packet_len);
  reset_uart(); LOCAL.endless = LOCAL.fail_read = true;
  localBusPoll(); assert(LOCAL.reads == 1 && updates == 1 && !rx_packet_len);

  reset_uart(); now_ms = UINT32_MAX - 2; LOCAL.bytes = {1, 2, 3};
  localBusPoll(); assert(rx_packet_len == 3); now_ms += 6; localBusPoll();
  assert(!rx_packet_len && flushed == LOCAL.bytes);
#ifdef UNIVERSAL
  reset_uart(); binary = true; binary_mode = BINARY_FRAME_IDLE;
  LOCAL.bytes = {1, 2, 3}; localBusPoll(); assert(rx_packet_len == 3);
  now_ms += 6; localBusPoll(); assert(!rx_packet_len && flushed == LOCAL.bytes);
  reset_uart(); binary_mode = BINARY_FRAME_FIXED; LOCAL.bytes = {1, 2, 3, 4};
  localBusPoll(); assert(rx_packet_len == 1 && flushed.size() == 3);
  now_ms += 6; localBusPoll(); assert(rx_packet_len == 1); // No invented idle boundary in fixed framing.
#endif
}
int main() {
  test_settings(); test_rx();
  puts("PASS: actual serial settings rejection/commit and bounded RX, backlog, order, errors, idle and wrap");
}
