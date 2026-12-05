#include "MasterFirmwareHeader.h"
#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <map>
#include <string>

struct String : std::string {
  using std::string::string;
  using std::string::operator+=;
  String(const std::string& s) : std::string(s) {}
  String(uint32_t n) : std::string(std::to_string(n)) {}
  String& operator+=(uint32_t n) { append(std::to_string(n)); return *this; }
};
#define F(s) s
enum { UPLOAD_FILE_START, UPLOAD_FILE_WRITE, UPLOAD_FILE_END, UPLOAD_FILE_ABORTED, HTTP_POST };
struct HTTPUpload { int status = 0; uint8_t* buf = nullptr; size_t currentSize = 0; } test_upload;
static uint32_t now = 0, write_delay = 0;
static int current_task = 1;
static bool authenticated = true;
static uint32_t millis() { return now; }
static void master_update_service();
static void master_update_request_finished();
class WebServer {
public:
  explicit WebServer(int) {}
  struct Route { std::function<void()> done, upload; };
  std::map<std::string, Route> routes;
  std::map<std::string, String> args;
  std::function<void()> request;
  int response = 0;
  String message;
  HTTPUpload& upload() { return test_upload; }
  String arg(const char* key) { return args[key]; }
  bool hasArg(const char* key) { return args.count(key) != 0; }
  void send(int status, const char*, const String& body) { response = status; message = body; }
  void on(const char* path, int, std::function<void()> done, std::function<void()> up = {}) { routes[path] = {done, up}; }
  void handleClient() { if (request) { auto run = request; request = {}; run(); } }
};
#include "ota_webserver.inc"
static MasterOtaWebServer web(80);
static bool web_require_auth() {
  if (!authenticated) web.send(401, "text/plain", "unauthorized");
  return authenticated;
}
static bool developer = false, metadata_ok = true, payload_ok = true, crypto_ok = true;
static bool developer_override_active() { return developer; }
static bool firmware_signature_allowed(const String& value, const char*) { return metadata_ok && value == "signed"; }
struct Auth {
  bool begin(const String& value, uint32_t, const char*) { return metadata_ok && value == "auth"; }
  bool update(const uint8_t*, size_t) { return crypto_ok; }
  bool finish() { return crypto_ok; }
  void reset() {}
  const char* error() { return "crypto failed"; }
} master_update_auth;
struct Updater {
  unsigned begins = 0, writes = 0, ends = 0, aborts = 0;
  bool running = false, begin_ok = true, write_ok = true, end_ok = true;
  bool isRunning() { assert(current_task == 1); return running; }
  bool begin(size_t) { assert(current_task == 1 && !running); ++begins; running = begin_ok; return begin_ok; }
  size_t write(const uint8_t*, size_t n) { assert(current_task == 1 && running); ++writes; now += write_delay; return write_ok ? n : 0; }
  bool end(bool) { assert(current_task == 1 && running); ++ends; if (end_ok) running = false; return end_ok; }
  void abort() { assert(current_task == 1 && running); ++aborts; running = false; }
} Update;
struct Scheduler {
  bool displaying = false;
  void notifyDisplayUpdate(bool active, uint8_t, uint8_t, uint32_t = 0) { displaying = active; }
} scheduler;
static constexpr uint8_t ADDR_MASTER = 1;
static constexpr size_t UPDATE_SIZE_UNKNOWN = size_t(-1);
#if defined(CONFIG_IDF_TARGET_ESP32P4)
static constexpr uint8_t CHIP = 18;
#else
static constexpr uint8_t CHIP = 9;
#endif
struct Esp { uint16_t revision = CHIP == 18 ? 300 : 0; uint16_t getChipRevision() { return revision; } } ESP;
static MasterFirmwareHeader master_firmware_header(CHIP);
#include "ota_globals.inc"
static bool master_update_header_checked = false, master_update_payload_signature_verified = false;
static bool master_update_unsafe_fw_type = false;
static uint32_t master_update_signature_probe_bytes = 0;
static uint8_t master_update_signature_overlap[96]{}, master_update_signature_overlap_len = 0;
static char update_status_msg[96]{};
static void master_firmware_signature_marker(char* value, size_t capacity) { std::snprintf(value, capacity, "marker"); }
static void firmware_signature_probe_feed(const uint8_t*, size_t n, const char*, bool& valid,
    uint32_t& bytes, uint8_t*, uint8_t&) { bytes += uint32_t(n); valid = payload_ok; }
static void firmware_signature_probe_reset(bool& valid, uint32_t& bytes, uint8_t* overlap, uint8_t& len) {
  valid = false; bytes = 0; len = 0; std::memset(overlap, 0, 96);
}
static String update_page(const String& message) { return message; }
static void master_update_abort_active();
#include "multipart.h"
static void register_routes() {
#include "ota_routes.inc"
}
static uint8_t image[32]{};
static unsigned cases = 0;
static void reset(bool unsafe = false) {
  ++cases; Update = {}; scheduler = {}; now = write_delay = 0; current_task = 1;
  web.args = {{"size", "32"}, {"sig", "signed"}, {"auth", "auth"}, {"offset", "0"}};
  web.request = {}; web.response = 0; web.message.clear();
  developer = unsafe; if (unsafe) web.args["unsafe"] = "1";
  metadata_ok = payload_ok = crypto_ok = authenticated = true;
  master_update_active = false; master_update_ok = master_chunk_ok = master_update_unsafe_fw_type = false;
  master_update_committed = master_update_legacy = master_upload_owned = master_upload_pending = master_legacy_request_ok = false;
  master_update_restart_due_ms.store(0); master_update_last_activity_ms = 0;
  master_update_offset = master_update_size = master_update_speed_bps = 0; master_update_progress = 0;
  update_status_msg[0] = master_upload_error[0] = 0; master_update_signature_reset();
  std::memset(image, 0, sizeof(image)); image[0] = 0xE9; image[1] = 4; image[12] = CHIP;
  if constexpr (CHIP == 18) { image[15] = 44; image[16] = 1; }
}
static void send(int status, uint8_t* data = nullptr, size_t size = 0, bool legacy = true) {
  test_upload = {status, data, size};
  if (legacy) web_handle_master_update_upload(); else web.routes.at("/update/master/chunk").upload();
}
static void http(const char* path) { web.routes.at(path).done(); }
static void begin() { http("/update/master/begin"); assert(master_update_active && Update.running && web.response == 200); }
static void chunk(uint8_t* data = image, size_t n = 32) {
  web.request = [=]() { send(UPLOAD_FILE_START, nullptr, 0, false); send(UPLOAD_FILE_WRITE, data, n, false);
    send(UPLOAD_FILE_END, nullptr, 0, false); http("/update/master/chunk"); };
  web.handleClient();
}
static void assert_clean() {
  if (master_update_offset || master_update_size || master_update_progress || master_update_speed_bps)
    std::fprintf(stderr, "case %u: inactive counters offset=%u size=%u progress=%u speed=%u\n", cases,
      master_update_offset, master_update_size, unsigned(master_update_progress), master_update_speed_bps);
  assert(!master_update_active && !Update.running && !master_update_ok && !master_chunk_ok);
  assert(!master_upload_owned && !master_upload_pending && !master_update_legacy);
  assert(!master_update_restart_due_ms.load() && !master_update_committed && !scheduler.displaying);
  assert(master_update_offset == 0 && master_update_size == 0 && master_update_progress == 0 && master_update_speed_bps == 0);
  assert(!master_update_header_checked && !master_update_payload_signature_verified && master_update_signature_probe_bytes == 0);
}
static void assert_committed(uint32_t due) {
  assert(master_update_committed && master_update_ok && !master_update_active && !Update.running);
  assert(Update.ends == 1 && Update.aborts == 0 && master_update_restart_due_ms.load() == due);
}
int main() {
  register_routes();
  // Exhaustive split-header coverage retained from the original multipart test.
  for (bool unsafe : {false, true}) for (const uint8_t chip : {uint8_t(9), uint8_t(18)}) {
    for (size_t split = 0; split <= sizeof(image); ++split) {
      reset(unsafe); image[12] = chip;
      send(UPLOAD_FILE_START); send(UPLOAD_FILE_WRITE, image, split);
      send(UPLOAD_FILE_WRITE, image + split, sizeof(image) - split); send(UPLOAD_FILE_END);
      assert(master_update_ok == (chip == CHIP)); assert(Update.ends == (chip == CHIP ? 1U : 0U));
      if (chip == CHIP) assert_committed(3000); else { assert(Update.aborts == 1); assert_clean(); }
    }
  }
  reset(); metadata_ok = false; send(UPLOAD_FILE_START); send(UPLOAD_FILE_END); assert(Update.begins == 0 && Update.ends == 0);
  reset(); send(UPLOAD_FILE_START); send(UPLOAD_FILE_WRITE, image, 23); send(UPLOAD_FILE_END); assert_clean();
  reset(); send(UPLOAD_FILE_START); payload_ok = false; send(UPLOAD_FILE_WRITE, image, 32); send(UPLOAD_FILE_END); assert_clean();
  reset(); send(UPLOAD_FILE_START); send(UPLOAD_FILE_WRITE, image, 32); crypto_ok = false; send(UPLOAD_FILE_END); assert_clean();
  reset(); begin(); chunk(); http("/update/master/abort"); assert_clean(); begin(); assert(Update.begins == 2);
  reset(); begin(); now = 29999; web.handleClient(); assert(master_update_active && Update.aborts == 0);
  now = 30000; current_task = 2; assert(Update.aborts == 0); current_task = 1; web.handleClient();
  assert(Update.aborts == 1 && std::strstr(update_status_msg, "timed out")); assert_clean(); begin();
  reset(); now = UINT32_MAX - 100; begin(); now += 29999; web.handleClient(); assert(master_update_active);
  ++now; web.handleClient(); assert_clean(); begin();
  reset(); begin(); now = 29000; chunk(image, 24); assert(master_update_last_activity_ms == 29000);
  now = 58999; web.handleClient(); assert(master_update_active); ++now; web.handleClient(); assert_clean(); begin();
  reset(); begin(); now = 29000; http("/update/master/begin");
  assert(web.response == 409 && master_update_last_activity_ms == 0 && !update_status_msg[0]);
  web.args["offset"] = "999"; chunk(); assert(master_update_active && master_update_last_activity_ms == 0);
  now = 30000; web.request = []() { begin(); }; web.handleClient();
  assert(Update.aborts == 1 && Update.begins == 2 && master_update_last_activity_ms == 30000);
  reset(); begin(); now = 29000; write_delay = 45000; chunk();
  assert(master_update_active && Update.aborts == 0 && master_update_last_activity_ms == 74000);
  now += 29999; web.handleClient(); assert(master_update_active); http("/update/master/end"); assert_committed(now + 3000);

  // Truncation before/after file END, with and without parser ABORT callbacks.
  for (bool legacy : {false, true}) for (bool file_end : {false, true}) for (bool callback : {false, true}) {
    reset(); if (!legacy) begin();
    web.request = [=]() {
      send(UPLOAD_FILE_START, nullptr, 0, legacy); send(UPLOAD_FILE_WRITE, image, 32, legacy);
      if (file_end) send(UPLOAD_FILE_END, nullptr, 0, legacy);
      if (callback) send(UPLOAD_FILE_ABORTED, nullptr, 0, legacy);
    };
    web.handleClient();
    if (legacy && file_end) {
      assert_committed(3000); master_update_abort_active(); assert_committed(3000);
      http("/update/master/abort"); assert(web.response == 409); assert_committed(3000);
    } else { assert(Update.aborts == 1); assert_clean(); begin(); }
  }
  // Rejected requests must neither cancel nor poison an existing owner's status.
  reset(); begin(); chunk(image, 24); const auto before = master_update_offset;
  http("/update/master/begin"); assert(web.response == 409 && Update.begins == 1 && master_update_offset == before && !update_status_msg[0]);
  web.request = []() { send(UPLOAD_FILE_START); send(UPLOAD_FILE_WRITE, image, 32); send(UPLOAD_FILE_END); send(UPLOAD_FILE_ABORTED); web_handle_master_update_done(); };
  web.handleClient(); assert(web.response == 409 && master_update_active && Update.aborts == 0 && master_update_offset == before && !update_status_msg[0]);
  web.args["offset"] = "999"; chunk(); assert(web.response == 409 && master_update_active && Update.aborts == 0 && master_update_offset == before && !update_status_msg[0]);
  web.args["offset"] = "24"; chunk(image + 24, 8); http("/update/master/end"); assert_committed(3000);
  reset(); Update.running = true; http("/update/master/begin"); assert(web.response == 409 && Update.begins == 0);
  send(UPLOAD_FILE_START); send(UPLOAD_FILE_ABORTED); master_update_request_finished(); master_update_abort_active(); assert(Update.running && Update.aborts == 0);
  reset(); http("/update/master/end"); send(UPLOAD_FILE_ABORTED, nullptr, 0, false); assert(Update.ends == 0 && Update.aborts == 0 && web.response == 409);
  // Exercise auth wrappers extracted verbatim from production route registration.
  reset(); begin(); chunk(image, 24); authenticated = false;
  for (const char* endpoint : {"/update/master/begin", "/update/master/end", "/update/master/abort"}) { http(endpoint); assert(web.response == 401); }
  chunk(); assert(web.response == 401 && master_update_active && Update.aborts == 0 && master_update_offset == 24 && !update_status_msg[0]);
  authenticated = true; web.args["offset"] = "24"; chunk(image + 24, 8); http("/update/master/end"); assert_committed(3000);
  // A rejected begin has not acquired Update; counters may retain its request
  // metadata, but no writer/display lease may survive or be aborted as an owner.
  reset(); Update.begin_ok = false; http("/update/master/begin"); assert(web.response == 500);
  assert(!master_update_active && !Update.running && !scheduler.displaying && Update.aborts == 0);
  Update.begin_ok = true; begin();
  reset(); Update.begin_ok = false; send(UPLOAD_FILE_START);
  assert(!master_update_active && !Update.running && !scheduler.displaying && Update.aborts == 0);
  Update.begin_ok = true; begin();
  for (bool legacy : {false, true}) {
    reset(); if (legacy) send(UPLOAD_FILE_START); else begin(); Update.write_ok = false;
    if (legacy) send(UPLOAD_FILE_WRITE, image, 32); else chunk(); assert_clean(); Update.write_ok = true; begin();
    reset(); if (legacy) { send(UPLOAD_FILE_START); send(UPLOAD_FILE_WRITE, image, 32); } else { begin(); chunk(); }
    Update.end_ok = false; if (legacy) send(UPLOAD_FILE_END); else http("/update/master/end");
    assert(Update.aborts == 1); assert_clean(); Update.end_ok = true; begin();
    reset(); if (legacy) send(UPLOAD_FILE_START); else begin();
    if (legacy) send(UPLOAD_FILE_WRITE, image, 33); else chunk(image, 33); assert(Update.writes == 0); assert_clean(); begin();
    reset(); if (legacy) { send(UPLOAD_FILE_START); send(UPLOAD_FILE_WRITE, image, 24); send(UPLOAD_FILE_END); }
    else { begin(); chunk(image, 24); http("/update/master/end"); } assert_clean(); begin();
    reset(); image[0] = 0; if (legacy) { send(UPLOAD_FILE_START); send(UPLOAD_FILE_WRITE, image, 32); } else { begin(); chunk(); }
    assert_clean(); begin();
    reset(); if (legacy) send(UPLOAD_FILE_START); else begin(); crypto_ok = false;
    if (legacy) send(UPLOAD_FILE_WRITE, image, 32); else chunk(); assert_clean(); crypto_ok = true; begin();
  }
  reset(); begin(); chunk(); http("/update/master/end"); const uint32_t due = master_update_restart_due_ms.load();
  for (unsigned i = 0; i < 3; ++i) {
    master_update_abort_active(); http("/update/master/abort"); http("/update/master/begin");
    send(UPLOAD_FILE_ABORTED, nullptr, 0, false); send(UPLOAD_FILE_START); send(UPLOAD_FILE_ABORTED);
    now += 60000; web.handleClient(); assert_committed(due); http("/update/master/end"); assert(web.response == 200); assert_committed(due);
  }
  reset(); now = UINT32_MAX - 2999; begin(); chunk(); http("/update/master/end"); assert_committed(1);
  reset(); begin(); chunk(); http("/update/master/end"); master_update_restart_due_ms.store(0);
  master_update_abort_active(); assert(master_update_committed && master_update_ok && Update.aborts == 0);
  reset(); master_update_restart_due_ms.store(123); master_update_abort_active(); assert(Update.aborts == 0 && master_update_restart_due_ms.load() == 123);
  reset(); send(UPLOAD_FILE_START); send(UPLOAD_FILE_WRITE, image, 32); send(UPLOAD_FILE_END);
  assert_committed(3000); web.args["xhr"] = "1"; web_handle_master_update_done();
  assert(web.response == 200); assert_committed(3000); web.args.erase("xhr"); web_handle_master_update_done();
  assert(web.response == 200); assert_committed(3000);
  for (bool unsafe : {false, true}) { reset(unsafe); image[15] = 244; image[16] = 1; begin(); chunk(); assert_clean(); }
  std::printf("PASS: actual MCU OTA chip %u: %u scenarios; split headers, auth/ownership, idle/wrap, slow healthy writes, truncation, flash failures, retry and commit latch\n", CHIP, cases);
}
