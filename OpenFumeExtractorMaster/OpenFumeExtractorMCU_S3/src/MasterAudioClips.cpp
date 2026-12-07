#include "sdkconfig.h"
#if defined(CONFIG_IDF_TARGET_ESP32P4)
#include "MasterAudioClips.h"
#include <Arduino.h>
#include <LittleFS.h>
#include <esp_heap_caps.h>
#include <freertos/semphr.h>
#include <atomic>

namespace ofe_audio {
namespace {
struct Slot {
  SemaphoreHandle_t access = nullptr;
  uint8_t* bytes = nullptr;
  std::atomic<uint32_t> size{0};
} slots[CLIP_SLOTS];
SemaphoreHandle_t uploads = nullptr;
bool ready = false;
std::atomic<const char*> last_error{""};
struct Import {
  uint32_t token = 0, touched = 0;
  uint8_t slot = 0;
  uint8_t* bytes = nullptr;
  size_t expected = 0, received = 0;
} incoming;
class Guard {
public:
  explicit Guard(SemaphoreHandle_t semaphore) : semaphore_(semaphore), locked_(semaphore && xSemaphoreTake(semaphore, 0) == pdTRUE) {}
  ~Guard() { if (locked_) xSemaphoreGive(semaphore_); }
  explicit operator bool() const { return locked_; }
private:
  SemaphoreHandle_t semaphore_; bool locked_;
};
void path(char (&value)[24], uint8_t slot, bool staged = false) { snprintf(value, sizeof(value), "/audio/clip%u.%s", slot + 1, staged ? "tmp" : "wav"); }
bool fail(const char* reason) { last_error.store(reason); return false; }
void resetImport() {
  if (incoming.bytes) heap_caps_free(incoming.bytes);
  if (incoming.token) xSemaphoreGive(slots[incoming.slot].access);
  incoming = {};
}
void expire() {
  if (incoming.token && uint32_t(millis() - incoming.touched) >= 30000) { resetImport(); last_error.store("UPLOAD_EXPIRED"); }
}
uint8_t* allocate(size_t size) { return static_cast<uint8_t*>(heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)); }
bool verify(const char* name, const uint8_t* data, size_t size) {
  File file = LittleFS.open(name, "r");
  if (!file || file.size() != size) return false;
  uint8_t block[512];
  for (size_t offset = 0; offset < size;) {
    const size_t count = size - offset < sizeof(block) ? size - offset : sizeof(block);
    if (file.read(block, count) != count || memcmp(block, data + offset, count)) return false;
    offset += count; delay(1);
  }
  return true;
}
} // namespace
ClipLease::ClipLease(ClipLease&& other) noexcept : slot_(other.slot_), data_(other.data_), size_(other.size_) {
  other.slot_ = -1; other.data_ = nullptr; other.size_ = 0;
}
ClipLease::~ClipLease() { if (slot_ >= 0) xSemaphoreGive(slots[slot_].access); }
ClipLease acquireClip(uint8_t slot) {
  ClipLease lease;
  if (!ready || slot >= CLIP_SLOTS || xSemaphoreTake(slots[slot].access, 0) != pdTRUE) return lease;
  if (!slots[slot].bytes) { xSemaphoreGive(slots[slot].access); return lease; }
  lease.slot_ = slot; lease.data_ = slots[slot].bytes; lease.size_ = slots[slot].size.load(); return lease;
}
ClipInfo clipInfo(uint8_t slot) {
  if (!ready || slot >= CLIP_SLOTS) return {};
  const auto bytes = slots[slot].size.load();
  Guard guard(slots[slot].access);
  return {bytes, bytes > WAVE_HEADER_BYTES ? uint32_t((bytes - WAVE_HEADER_BYTES) * 1000 / (CLIP_RATE * 2)) : 0, !guard};
}
void clipsBegin(bool filesystem_ready) {
  if (ready || !filesystem_ready) return;
  if (!uploads) uploads = xSemaphoreCreateBinary();
  if (!uploads) { fail("NO_MEMORY"); return; }
  xSemaphoreGive(uploads);
  for (auto& slot : slots) {
    if (!slot.access) slot.access = xSemaphoreCreateBinary();
    if (!slot.access) { fail("NO_MEMORY"); return; }
    xSemaphoreGive(slot.access);
  }
  if (!LittleFS.exists("/audio") && !LittleFS.mkdir("/audio")) { fail("FILESYSTEM_UNAVAILABLE"); return; }
  for (uint8_t i = 0; i < CLIP_SLOTS; ++i) {
    char name[24]; path(name, i, true); LittleFS.remove(name); path(name, i);
    File file = LittleFS.open(name, "r");
    if (!file) continue;
    const size_t size = file.size();
    if (size <= WAVE_HEADER_BYTES || size > MAX_CLIP_BYTES) continue;
    uint8_t* data = allocate(size);
    if (!data) { fail("NO_MEMORY"); continue; }
    if (file.read(data, size) == size && canonicalWave(data, size)) { slots[i].bytes = data; slots[i].size.store(uint32_t(size)); }
    else heap_caps_free(data);
  }
  ready = true;
}
uint32_t clipUploadBegin(uint8_t slot, size_t size) {
  Guard guard(uploads);
  if (!ready || !guard) { fail("FILESYSTEM_UNAVAILABLE_OR_BUSY"); return 0; }
  expire();
  if (incoming.token || slot >= CLIP_SLOTS || size <= WAVE_HEADER_BYTES || size > MAX_CLIP_BYTES || (size & 1)) { fail("INVALID_OR_BUSY_IMPORT"); return 0; }
  if (xSemaphoreTake(slots[slot].access, 0) != pdTRUE) { fail("SOUND_IS_PLAYING"); return 0; }
  uint8_t* data = allocate(size);
  if (!data) { xSemaphoreGive(slots[slot].access); fail("NO_MEMORY"); return 0; }
  uint32_t token = esp_random(); if (!token) token = 1;
  incoming = {token, millis(), slot, data, size, 0}; last_error.store(""); return token;
}
bool clipUploadAppend(uint32_t token, const uint8_t* data, size_t size) {
  Guard guard(uploads);
  if (!guard) return fail("IMPORT_BUSY");
  expire();
  if (!token || token != incoming.token || !data || !size || size > incoming.expected - incoming.received) return fail("INVALID_UPLOAD_CHUNK");
  memcpy(incoming.bytes + incoming.received, data, size); incoming.received += size; incoming.touched = millis(); return true;
}
bool clipUploadCommit(uint32_t token) {
  Guard guard(uploads);
  if (!guard) return fail("IMPORT_BUSY");
  expire();
  if (!token || token != incoming.token) return fail("INVALID_UPLOAD_TOKEN");
  auto finish = [](const char* reason) { resetImport(); return fail(reason); };
  if (incoming.received != incoming.expected || !canonicalWave(incoming.bytes, incoming.received)) return finish("INVALID_PCM_WAV");
  const size_t total = LittleFS.totalBytes(), used = LittleFS.usedBytes();
  if (used > total || total - used < incoming.expected + 65536) return finish("INSUFFICIENT_FLASH_SPACE");
  char target[24], staged[24]; path(target, incoming.slot); path(staged, incoming.slot, true);
  LittleFS.remove(staged);
  File file = LittleFS.open(staged, "w");
  if (!file) return finish("FILE_WRITE_FAILED");
  bool ok = true;
  for (size_t offset = 0; offset < incoming.expected;) {
    const size_t size = incoming.expected - offset < 4096 ? incoming.expected - offset : 4096;
    if (file.write(incoming.bytes + offset, size) != size) { ok = false; break; }
    offset += size; delay(1);
  }
  file.flush(); file.close();
  if (!ok || !verify(staged, incoming.bytes, incoming.expected)) { LittleFS.remove(staged); return finish("FILE_VERIFY_FAILED"); }
  // Never remove the old target first. LittleFS rename replaces it atomically.
  if (!LittleFS.rename(staged, target)) { LittleFS.remove(staged); return finish("FILE_RENAME_FAILED"); }
  auto& slot = slots[incoming.slot];
  heap_caps_free(slot.bytes); slot.bytes = incoming.bytes; slot.size.store(uint32_t(incoming.expected));
  incoming.bytes = nullptr; resetImport(); last_error.store(""); return true;
}
void clipUploadAbort(uint32_t token) { Guard guard(uploads); if (guard && token && incoming.token == token) resetImport(); }
void clipServiceTick() { Guard guard(uploads); if (guard) expire(); }
bool clipErase(uint8_t slot) {
  Guard upload_guard(uploads);
  if (!ready || !upload_guard) return fail("FILESYSTEM_UNAVAILABLE_OR_BUSY");
  expire();
  if (incoming.token || slot >= CLIP_SLOTS) return fail("INVALID_OR_BUSY_IMPORT");
  Guard slot_guard(slots[slot].access);
  if (!slot_guard) return fail("SOUND_IS_PLAYING");
  char name[24]; path(name, slot);
  if (LittleFS.exists(name) && !LittleFS.remove(name)) return fail("FILE_DELETE_FAILED");
  heap_caps_free(slots[slot].bytes); slots[slot].bytes = nullptr; slots[slot].size.store(0); last_error.store(""); return true;
}
const char* clipError() { return last_error.load(); }
} // namespace ofe_audio
#endif
