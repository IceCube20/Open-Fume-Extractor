#pragma once
#include <stddef.h>
#include <stdint.h>

namespace ofe_task_health {
constexpr size_t CAPACITY = 64;
constexpr size_t NAME_BYTES = 24;
constexpr uint32_t SAMPLE_MS = 5000, REPORT_MS = 30000, HEAP_MS = 30000;
constexpr uint32_t WARN_BYTES = 1024, CRITICAL_BYTES = 256;

inline void copyName(char* out, const char* text, size_t readable) {
  size_t i = 0;
  if (text) for (; i + 1 < NAME_BYTES && i < readable && text[i]; ++i) {
    const unsigned char c = static_cast<unsigned char>(text[i]);
    out[i] = c >= 32 && c < 127 ? char(c) : '?';
  }
  out[i] = 0;
}

class Names {
 public:
  void add(uintptr_t handle, uint32_t id, const char* name, size_t readable) {
    if (!handle) return;
    Entry* entry = nullptr;
    for (auto& row : rows_) if (row.handle == handle || !row.handle) { entry = &row; break; }
    if (!entry) { entry = &rows_[next_]; next_ = (next_ + 1) % CAPACITY; }
    entry->handle = handle; entry->id = id; copyName(entry->name, name, readable);
  }
  bool get(uintptr_t handle, uint32_t id, char* name) const {
    for (const auto& row : rows_) if (handle && row.handle == handle && row.id == id) {
      copyName(name, row.name, NAME_BYTES); return true;
    }
    name[0] = 0; return false;
  }
 private:
  struct Entry { uintptr_t handle = 0; uint32_t id = 0; char name[NAME_BYTES]{}; };
  Entry rows_[CAPACITY]{};
  size_t next_ = 0;
};

class Warnings {
 public:
  void begin() { for (auto& row : rows_) row.seen = false; }
  bool observe(uintptr_t handle, uint32_t id, uint32_t freeBytes) {
    Row* found = nullptr;
    for (auto& row : rows_) if (row.handle == handle && row.id == id && handle) { found = &row; break; }
    const bool fresh = !found;
    if (!found) for (auto& row : rows_) if (!row.handle) { found = &row; break; }
    if (!found || !handle) return handle && freeBytes <= WARN_BYTES;
    if (fresh) { *found = {}; found->handle = handle; found->id = id; found->lowest = UINT32_MAX; }
    found->seen = true;
    const uint8_t level = freeBytes <= CRITICAL_BYTES ? 2 : freeBytes <= WARN_BYTES ? 1 : 0;
    const bool warn = level && (fresh || level > found->level ||
        (freeBytes < found->lowest && found->lowest - freeBytes >= 128));
    if (warn) found->lowest = freeBytes;
    if (level > found->level) found->level = level;
    return warn;
  }
  void finish() { for (auto& row : rows_) if (!row.seen) row = {}; }
 private:
  struct Row { uintptr_t handle = 0; uint32_t id = 0, lowest = UINT32_MAX; uint8_t level = 0; bool seen = false; };
  Row rows_[CAPACITY]{};
};

inline bool due(uint32_t now, uint32_t then, uint32_t interval) { return uint32_t(now - then) >= interval; }
}  // namespace ofe_task_health
