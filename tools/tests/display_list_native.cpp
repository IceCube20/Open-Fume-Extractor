#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

enum { MAX_PAYLOAD = 192, DISPLAY_MODULE_CAPACITY = 33, ADDR_MASTER = 1, MODULE_UNKNOWN = 0 };
enum { STATUS_OK, STATUS_BAD_LEN, STATUS_BAD_VALUE };
enum { DISPLAY_VIEW_HOME, DISPLAY_VIEW_MODULE_LIST, UI_DEFER_MODULE_LIST = 2, UI_DEFER_BUS_UPDATE = 4, UI_DEFER_APP_VALUES = 8 };
struct Frame { uint8_t len = 0; uint8_t payload[MAX_PAYLOAD]{}; };
#include "summary.inc.h"
static DisplayModuleSummary module_summaries[DISPLAY_MODULE_CAPACITY];
static uint8_t module_total, module_list_cache_request_start, display_view_mode, display_view_arg;
static uint32_t last_master_uptime_s;
static bool master_uptime_valid, home_module_list_refresh_pending;
static struct { bool update_active; uint8_t update_target; } status;
static int response, ui_calls, expected_calls;
static uint32_t get_u32_le(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
static bool update_is_local_display_target(uint8_t n) { return n == 0x40; }
static void reset_expected_modules() { ++expected_calls; }
static void bus_update_ensure_module_row() { ++ui_calls; }
static void send_status_response(const Frame&, int code) { response = code; }
static bool ui_needs_defer() { return true; }
static void ui_defer_flags(unsigned) { ++ui_calls; }
static void lv_update_module_list() { ++ui_calls; }
static void lv_update_app_values() { ++ui_calls; }
static void learn_expected_modules_from_current_list() { ++expected_calls; }
#include "handlers.inc.h"

static Frame page(const std::vector<uint8_t>& bytes) {
  assert(bytes.size() <= MAX_PAYLOAD);
  Frame f; f.len = uint8_t(bytes.size()); memcpy(f.payload, bytes.data(), bytes.size()); return f;
}
static void append_entry(std::vector<uint8_t>& bytes, uint8_t addr, const std::string& suffix, const std::string& name) {
  for (uint8_t n : {addr, uint8_t(3), uint8_t(1), uint8_t(1), uint8_t(2), uint8_t(3), uint8_t(suffix.size())}) bytes.push_back(n);
  bytes.insert(bytes.end(), suffix.begin(), suffix.end());
  bytes.insert(bytes.end(), {0xFF, 0, 0, 0, 0x23, 0, 0, 0, uint8_t(name.size())});
  bytes.insert(bytes.end(), name.begin(), name.end());
}
static void reset() {
  memset(module_summaries, 0, sizeof(module_summaries));
  module_total = 3; module_list_cache_request_start = 2; display_view_mode = DISPLAY_VIEW_HOME; display_view_arg = 7;
  master_uptime_valid = false; last_master_uptime_s = 0; status = {};
  home_module_list_refresh_pending = true; response = -1; ui_calls = expected_calls = 0;
}
static void reject(const Frame& f) {
  reset(); handle_display_module_list(f);
  assert(response == STATUS_BAD_LEN || response == STATUS_BAD_VALUE);
  assert(module_total == 3 && module_list_cache_request_start == 2 && display_view_arg == 7);
  assert(!ui_calls && !expected_calls && home_module_list_refresh_pending && !master_uptime_valid);
  for (const auto& summary : module_summaries) assert(!summary.valid);
}
int main() {
  std::vector<uint8_t> bytes{1, 2, 0, 2};
  append_entry(bytes, 0x20, "RC", "Fan/IO");
  append_entry(bytes, 0x30, "Developer", std::string(45, 'W'));
  const Frame good = page(bytes);
  assert(valid_display_module_list(good));
  reset(); handle_display_module_list(good);
  assert(response == STATUS_OK && module_total == 2 && module_summaries[0].addr == 0x20 && module_summaries[1].addr == 0x30);
  assert(!strcmp(module_summaries[0].name, "Fan/IO") && !strcmp(module_summaries[0].fw_suffix, "RC"));
  assert(strlen(module_summaries[1].fw_suffix) == sizeof(module_summaries[1].fw_suffix) - 1);
  assert(strlen(module_summaries[1].name) == sizeof(module_summaries[1].name) - 1);
  assert(expected_calls == 1 && !home_module_list_refresh_pending);

  // Every incomplete header/record/suffix/name must be rejected before publication.
  for (size_t length = 0; length < bytes.size(); ++length) {
    Frame cut = good; cut.len = uint8_t(length); reject(cut);
  }
  Frame bad = good; bad.payload[10] = 255; reject(bad);
  bad = good; bad.payload[3] = 3; reject(bad);
  bad = good; bad.payload[2] = 255; reject(bad);
  bad = good; bad.payload[0] = 2; reject(bad);
  bad = good; ++bad.len; reject(bad);

  // Reproduce the exact previous boundary: suffix + caps/uptime but NO name-length byte.
  bytes = {1, 1, 0, 1}; append_entry(bytes, 0x20, std::string(173, 'x'), "");
  assert(bytes.size() == 193); bytes.pop_back(); bad = page(bytes);
  assert(bad.len == MAX_PAYLOAD); reject(bad);

  reset(); auto empty = page({1, 0, 0, 0}); handle_display_module_list(empty);
  assert(response == STATUS_OK && module_total == 0);
  reset(); status.update_active = true; status.update_target = 0x20; handle_display_module_list(empty);
  assert(response == STATUS_OK && module_total == 3); // Retain foreign update placeholder.

  bytes = {1, 255, 32, 1}; append_entry(bytes, 0x20, "", "Last");
  reset(); display_view_mode = DISPLAY_VIEW_MODULE_LIST; handle_display_module_list(page(bytes));
  assert(response == STATUS_OK && module_total == 33 && module_summaries[32].valid && !display_view_arg);
  puts("PASS: actual display list parsing, all truncations, suffix/name boundaries, atomic rejection, capacity and OTA placeholder");
}
