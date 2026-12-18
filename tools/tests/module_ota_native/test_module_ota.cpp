#include <cassert>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
using std::min;

static uint32_t now_ms = 100;
static uint32_t millis() { return now_ms; }
static void delay(uint32_t ms) { now_ms += ms; }
struct Frame { uint8_t len = 0, cmd = 0; uint8_t payload[256] = {}; };
enum Status { STATUS_OK, STATUS_BUSY, STATUS_BAD_LEN, STATUS_BAD_VALUE };
enum { CMD_ENTITY_SET = 1, CMD_SAVE_CONFIG, CMD_PROFILE_BEGIN, CMD_PROFILE_CHUNK,
       CMD_PROFILE_END, CMD_FW_BEGIN, CMD_FW_CHUNK, CMD_FW_ABORT, CMD_FW_STATUS };
static Status status = STATUS_OK;
[[maybe_unused]] static void send_status_response(const Frame&, Status s) { status = s; }
[[maybe_unused]] static void rs485_status_response(const Frame&, Status s) { status = s; }
static uint32_t get_u32_le(const uint8_t* p) {
  return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}
static void put_u32_le(uint8_t* p, uint32_t n) {
  for (int i = 0; i < 4; ++i) p[i] = uint8_t(n >> (8 * i));
}
constexpr size_t UPDATE_SIZE_UNKNOWN = SIZE_MAX;
static std::vector<std::string> events;
struct FakeUpdate {
  bool running = false, fail_begin = false, fail_write = false, fail_end = false;
  int begins = 0, aborts = 0, writes = 0, ends = 0;
  bool allow_remaining = false;
  size_t size = 0;
  bool begin(size_t n) {
    events.emplace_back("begin");
    ++begins;
    if (running || fail_begin) return false;
    size = n; running = true; return true;
  }
  bool isRunning() const { return running; }
  void abort() { ++aborts; running = false; }
  size_t write(uint8_t*, size_t n) { ++writes; return fail_write ? 0 : n; }
  bool end(bool allow) { ++ends; allow_remaining = allow; if (fail_end) return false; running = false; return true; }
} Update;
struct { int restarts = 0; void restart() { ++restarts; } } ESP;
[[maybe_unused]] static void output_off() {}

class String {
  std::string value;
public:
  String(const char* s) : value(s) {}
  const char* c_str() const { return value.c_str(); }
  bool operator==(const char* s) const { return value == s; }
  void trim() {
    const auto start = value.find_first_not_of(" \r\n\t");
    if (start == std::string::npos) { value.clear(); return; }
    value = value.substr(start, value.find_last_not_of(" \r\n\t") - start + 1);
  }
  void toLowerCase() { for (char& c : value) c = char(std::tolower(static_cast<unsigned char>(c))); }
};

#include "module_state.inc.h"

#ifdef MODBUS_OTA
#include "LocalBusDiagnostics.h"
#include "OfeLocalUartTx.h"
static OfeLocalUartTx<1> local_tx(UART_NUM_2);
static ofe_local_diag::State local_diagnostics;
static std::vector<std::vector<uint8_t>> wire_frames;
static bool auto_ack = true;
static uint32_t wire_delay_ms = 0;
static uint32_t wire_due_ms = 0;
static bool uart_fail;
static std::vector<uint8_t> wire_current;
esp_err_t uart_get_tx_buffer_free_size(uart_port_t,size_t* n) {*n=512;return ESP_OK;}
int uart_write_bytes(uart_port_t,const void* p,size_t n) {
  const char* data=static_cast<const char*>(p);
  if(uart_fail) return -1;
  wire_current.assign(data,data+n);wire_due_ms=now_ms+wire_delay_ms;return int(n);
}
esp_err_t uart_wait_tx_done(uart_port_t,uint32_t wait) {
  assert(!wait);
  if(int32_t(now_ms-wire_due_ms)<0)return ESP_ERR_TIMEOUT;
  events.emplace_back("wire");wire_frames.push_back(wire_current);return ESP_OK;
}
static void localBusPoll() {
  if (auto_ack && !local_tx.busy()) pending_modbus_entity_id = 0;
}
static bool append_active_checksum(uint8_t* frame, uint8_t& len, uint8_t capacity) {
  assert(len + 2 <= capacity);
  frame[len++] = 0; frame[len++] = 0;
  return true;
}
static void bytes_preview(const uint8_t*,uint8_t,char*,size_t) {}
static void trace_log(uint8_t,uint8_t,uint8_t,const uint8_t*,uint8_t) {}
#else
struct IdleTx {bool busy() const{return false;}bool healthy()const{return true;}} local_tx;
static void local_tx_service() {}
#endif

#include "module_functions.inc.h"

static Frame begin_frame(uint32_t size = 16384) {
  Frame f; f.len = 4; put_u32_le(f.payload, size); return f;
}
static Frame chunk_frame(uint32_t offset = 0, uint8_t n = 3) {
  Frame f; f.len = uint8_t(n + 4); put_u32_le(f.payload, offset);
  memset(f.payload + 4, 0xE9, n); return f;
}
static void reset() {
  Update = {}; now_ms = 100; status = STATUS_OK; events.clear();
  fw_update_active = false; fw_update_offset = fw_update_size = fw_update_last_ms = 0;
  fw_update_buffer_reset(); ESP.restarts = 0;
#ifdef MODBUS_OTA
  for (auto& e : profile_entities) e = ProfileEntity();
  profile_entity_count = modbus_write_count = fw_update_safe_off_count = 0;
  profile_readback_entity_id = pending_modbus_entity_id = 0;
  fw_update_safe_off_failed = fw_update_safe_off_tx_pending = modbus_recovering = output_failsafe_active = false;
  pending_modbus_ms = modbus_recovery_ms = rx_packet_last_ms = rx_packet_len = 0;
  local_baud = 9600; modbus_slave = 1;
  auto_ack = true; wire_delay_ms = 0; wire_frames.clear(); local_diagnostics.reset();
  local_tx.reset();wire_current.clear();uart_fail=false;
#endif
}

static void test_ownership() {
  reset();
  Frame invalid; invalid.len = 3;
  OTA_BEGIN(invalid); assert(status == STATUS_BAD_LEN && Update.begins == 0);
  auto begin = begin_frame(); OTA_BEGIN(begin);
  assert(status == STATUS_OK && fw_update_active && Update.running && Update.begins == 1);
  assert(fw_update_size == 16384 && fw_update_offset == 0);
  now_ms += 10; OTA_BEGIN(begin);
  assert(status == STATUS_OK && Update.begins == 1 && fw_update_last_ms == now_ms);
  const auto before_reject = fw_update_last_ms;
  now_ms += 10; OTA_BEGIN(begin_frame(32768));
  assert(status == STATUS_BUSY && fw_update_active && Update.running && Update.begins == 1);
  assert(fw_update_last_ms == before_reject && fw_update_size == 16384);
  auto chunk = chunk_frame(); OTA_CHUNK(chunk);
  assert(status == STATUS_OK && fw_update_offset == 3 && fw_update_write_len == 3);
  const auto before_data_reject = fw_update_last_ms;
  const auto staged = fw_update_write_buffer[0];
  now_ms += 10; OTA_BEGIN(begin);
  assert(status == STATUS_BUSY && fw_update_active && Update.running && Update.begins == 1);
  assert(fw_update_last_ms == before_data_reject && fw_update_offset == 3);
  assert(fw_update_write_len == 3 && fw_update_write_buffer[0] == staged);
  OTA_CHUNK(chunk); assert(status == STATUS_OK && fw_update_offset == 3);
  fw_update_abort_local(); assert(!fw_update_active && !Update.running && Update.aborts == 1);
  OTA_BEGIN(begin); assert(status == STATUS_OK && Update.begins == 2 && fw_update_offset == 0 && fw_update_write_len == 0);

  reset(); OTA_BEGIN(begin_frame(0));
  assert(status == STATUS_OK && Update.size == UPDATE_SIZE_UNKNOWN);
  OTA_BEGIN(begin_frame(0)); assert(status == STATUS_OK && Update.begins == 1);
  OTA_BEGIN(begin_frame(16384)); assert(status == STATUS_BUSY && Update.begins == 1);

  reset(); Update.fail_begin = true; OTA_BEGIN(begin);
  assert(status == STATUS_BUSY && !fw_update_active && !Update.running);
  Update.fail_begin = false; OTA_BEGIN(begin); assert(status == STATUS_OK && Update.begins == 2);
  now_ms += FW_UPDATE_TIMEOUT_MS; fw_update_check_timeout(); assert(Update.running);
  ++now_ms; fw_update_check_timeout(); assert(!Update.running && !fw_update_active);

  reset(); now_ms = UINT32_MAX - 20; OTA_BEGIN(begin);
  now_ms += FW_UPDATE_TIMEOUT_MS + 1; fw_update_check_timeout();
  assert(!Update.running && !fw_update_active && Update.aborts == 1);

  // Recover a retained SDK session even if an earlier failure cleared the flag.
  reset(); OTA_BEGIN(begin); fw_update_active = false;
  OTA_BEGIN(begin); assert(status == STATUS_BUSY && Update.begins == 1 && Update.running);
  fw_update_abort_local(); assert(!Update.running && Update.aborts == 1);
  reset(); OTA_BEGIN(begin); fw_update_active = false;
  now_ms += FW_UPDATE_TIMEOUT_MS + 1; fw_update_check_timeout(); assert(!Update.running);

  reset(); OTA_BEGIN(begin_frame(3)); OTA_CHUNK(chunk); Update.fail_write = true;
  OTA_END(begin); assert(status == STATUS_BUSY && !Update.running && !fw_update_active);
  assert(Update.aborts == 1 && Update.ends == 0);
  reset(); OTA_BEGIN(begin_frame(3)); OTA_CHUNK(chunk); Update.fail_end = true;
  OTA_END(begin); assert(status == STATUS_BUSY && !Update.running && !fw_update_active);
  assert(Update.aborts == 1 && Update.ends == 1);
  reset(); OTA_BEGIN(begin_frame(3)); OTA_CHUNK(chunk); OTA_END(begin);
  assert(status == STATUS_OK && !Update.running && !fw_update_active && ESP.restarts == 1);
  assert(Update.ends == 1 && !Update.allow_remaining);
}

static void test_transfer_bounds() {
  Frame end;
  reset(); OTA_BEGIN(begin_frame(16384)); OTA_CHUNK(chunk_frame()); OTA_END(end);
  assert(status == STATUS_BAD_VALUE && !fw_update_active && !Update.running);
  assert(!Update.writes && !Update.ends && !ESP.restarts && Update.aborts == 1);
  OTA_BEGIN(begin_frame(3)); OTA_CHUNK(chunk_frame()); OTA_END(end);
  assert(status == STATUS_OK && ESP.restarts == 1);

  reset(); OTA_BEGIN(begin_frame(2)); OTA_CHUNK(chunk_frame());
  assert(status == STATUS_BAD_VALUE && !fw_update_active && !Update.running);
  assert(!Update.writes && fw_update_offset == 0 && fw_update_write_len == 0);

  reset(); OTA_BEGIN(begin_frame(4)); OTA_CHUNK(chunk_frame(0, 3));
  OTA_CHUNK(chunk_frame(3, 2));
  assert(status == STATUS_BAD_VALUE && !Update.writes && !Update.running);

  reset(); OTA_BEGIN(begin_frame(4)); OTA_CHUNK(chunk_frame(0, 3));
  OTA_CHUNK(chunk_frame(0, 3)); assert(status == STATUS_OK && fw_update_offset == 3);
  OTA_CHUNK(chunk_frame(3, 1)); OTA_END(end);
  assert(status == STATUS_OK && !Update.allow_remaining && ESP.restarts == 1);

  reset(); OTA_BEGIN(begin_frame(0)); OTA_END(end);
  assert(status == STATUS_BAD_VALUE && !Update.ends && !ESP.restarts && !Update.running);
  reset(); OTA_BEGIN(begin_frame(0)); OTA_CHUNK(chunk_frame()); OTA_END(end);
  assert(status == STATUS_OK && Update.allow_remaining && ESP.restarts == 1);

  // Corrupt/out-of-range counters must not wrap into an accepted duplicate.
  reset(); OTA_BEGIN(begin_frame(0)); fw_update_offset = UINT32_MAX - 1;
  OTA_CHUNK(chunk_frame(UINT32_MAX - 1, 3));
  assert(status == STATUS_BAD_VALUE && !Update.running && !Update.writes);
  reset(); OTA_BEGIN(begin_frame(0)); fw_update_offset = UINT32_MAX;
  OTA_CHUNK(chunk_frame(UINT32_MAX - 1, 3));
  assert(status == STATUS_BAD_VALUE && !Update.running);
}

#ifdef MODBUS_OTA
static ProfileEntity& entity(const char* role, const char* access = "wo", const char* type = "switch") {
  auto& e = profile_entities[profile_entity_count++];
  e.used = true; e.id = uint8_t(19 + profile_entity_count); e.reg = e.id;
  strcpy(e.role, role); strcpy(e.access, access); strcpy(e.type, type);
  strcpy(e.func, "write_register");
  return e;
}
static void activate(ProfileEntity& e) {
  e.bool_value = true; e.value = 1; e.command_shadow_valid = true; e.last_update_ms = 1;
}
static void test_modbus_safety() {
  reset(); auto& never = entity("main_output_power", "rw", "number"); never.value = never.min_value = 25;
  auto& default_zero_on = entity("output_enable"); default_zero_on.value_on = 0;
  auto_ack = false; OTA_BEGIN(begin_frame());
  assert(status == STATUS_OK && Update.begins == 1 && wire_frames.empty() && now_ms == 100);

  reset(); auto& enable = entity("main_output_enable"); activate(enable); enable.value_off = 7;
  auto& power = entity("output_power", "rw", "number"); activate(power); power.min_value = 20;
  power.scale_value = 2; power.offset_value = -10;  // Display OFF maps to raw 5, not literal zero.
  auto& unrelated = entity("work_active"); activate(unrelated);
  modbus_queue_write(unrelated.id, 0x06, 999);
  OTA_BEGIN(begin_frame());
  assert(status == STATUS_OK && Update.begins == 1 && wire_frames.size() == 2 && modbus_write_count == 0);
  assert((events == std::vector<std::string>{"wire", "wire", "begin"}));
  assert(wire_frames[0][5] == 7 && wire_frames[1][5] == 5 && fw_update_safe_off_count == 0);
  assert(power.value == 1);  // RW confirmation is not replaced by a command shadow.
  for (auto cmd : {CMD_ENTITY_SET, CMD_SAVE_CONFIG, CMD_PROFILE_BEGIN, CMD_PROFILE_CHUNK, CMD_PROFILE_END}) {
    Frame f; f.cmd = uint8_t(cmd); f.payload[0] = 10;
    assert(fw_update_reject_local_mutation(f) && status == STATUS_BUSY);
    f.payload[0] = 11; assert(fw_update_reject_local_mutation(f));
  }
  Frame status_frame; status_frame.cmd = CMD_FW_STATUS;
  assert(!fw_update_reject_local_mutation(status_frame));
  modbus_queue_write(unrelated.id, 0x06, 999);
  fw_update_safe_off_tick(); assert(modbus_write_count == 0 && wire_frames.size() == 2);
  fw_update_abort_local(); assert(!fw_update_reject_local_mutation(status_frame));

  // A request already in flight is bounded by timeout/recovery, not overwritten.
  reset(); auto& in_flight = entity("output_enable", "rw");
  pending_modbus_entity_id = in_flight.id; pending_modbus_func = 0x06; pending_modbus_ms = now_ms;
  auto_ack = false; OTA_BEGIN(begin_frame());
  assert(status == STATUS_OK && wire_frames.size() == 1 && now_ms >= 600 && now_ms < 2000);
  assert(pending_modbus_entity_id == in_flight.id && wire_frames[0][5] == 0);

  // Absent active devices still get OFF frames, not an invented ACK guarantee.
  reset(); local_baud = 300; wire_delay_ms = 267; auto_ack = false;
  activate(entity("main_output_enable")); activate(entity("output_enable"));
  OTA_BEGIN(begin_frame()); assert(status == STATUS_OK && wire_frames.size() == 2 && now_ms < 2400);

  // Too many slow outputs are a real bounded preflight failure, not pending status.
  reset(); local_baud = 300; wire_delay_ms = 267; auto_ack = false;
  for (int i = 0; i < 8; ++i) activate(entity("output_enable"));
  OTA_BEGIN(begin_frame());
  assert(status == STATUS_BUSY && Update.begins == 0 && !fw_update_active && now_ms <= 2368);
  assert(fw_update_safe_off_count > 0);
  const auto retained = fw_update_safe_off_count;
  fw_update_abort_local(); assert(fw_update_safe_off_count == retained);
  for (int i = 0; i < 20 && (fw_update_safe_off_count || local_tx.busy()); ++i) {
    now_ms += 1500; local_tx_service();fw_update_safe_off_tick(); now_ms += 300;local_tx_service();fw_update_safe_off_tick();
  }
  assert(fw_update_safe_off_count == 0 && wire_frames.size() == 8);
  for (const auto& frame : wire_frames) assert(frame[5] == 0);

  reset(); auto& coil = entity("output_enable"); activate(coil); strcpy(coil.func, "write_coil"); coil.value_off = 77;
  OTA_BEGIN(begin_frame()); assert(status == STATUS_OK && wire_frames[0][4] == 0 && wire_frames[0][5] == 0);
  reset(); activate(entity("output_enable", "wo", "button")); OTA_BEGIN(begin_frame());
  assert(status == STATUS_BUSY && Update.begins == 0 && wire_frames.empty());
  reset(); auto& invalid = entity("output_enable"); activate(invalid); invalid.slave = 255;
  OTA_BEGIN(begin_frame()); assert(status == STATUS_BUSY && Update.begins == 0 && wire_frames.empty());
  assert(fw_update_safe_off_count == 0 && invalid.bool_value);  // No false OFF shadow after invalid configuration.
  OTA_BEGIN(begin_frame()); assert(status == STATUS_BUSY && Update.begins == 0 && wire_frames.empty());
  invalid.slave = 1;
  OTA_BEGIN(begin_frame()); assert(status == STATUS_OK && wire_frames.size() == 1 && wire_frames[0][5] == 0);

  // Queue acceptance is not physical OFF. A driver error must retain its debt.
  reset();activate(entity("output_enable"));uart_fail=true;OTA_BEGIN(begin_frame());
  assert(status==STATUS_BUSY&&!Update.begins&&fw_update_safe_off_count==1&&wire_frames.empty());
  assert(fw_update_safe_off_tx_pending&&!local_tx.healthy());
  uart_fail=false;local_tx.reset();fw_update_safe_off_tx_pending=false;
  pending_modbus_entity_id=0;
  OTA_BEGIN(begin_frame());assert(status==STATUS_OK&&wire_frames.size()==1&&!fw_update_safe_off_count);
}
#endif

int main() {
  test_ownership();
  test_transfer_bounds();
#ifdef MODBUS_OTA
  test_modbus_safety();
#endif
  printf("%s: extracted OTA ownership and safety regressions PASS\n", MODULE_NAME);
}
