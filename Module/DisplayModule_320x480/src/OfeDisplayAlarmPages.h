#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace ofe_display_alarms {
// 32 modules can contribute at most two entries each, plus four system entries.
constexpr uint8_t capacity = 100;
constexpr uint8_t page_size = 6;
struct Item {
  uint8_t addr = 0, type = 0, code = 0, flags = 0;
  uint16_t value = 0;
};
struct Cache {
  Item items[capacity];
  uint8_t seen[(capacity + 7) / 8] = {};
  uint32_t generation = 0;
  uint8_t total = 0, available = 0;
  bool active = false;

  void reset() { active = false; available = total = 0; std::memset(seen, 0, sizeof(seen)); }
  static bool valid(const uint8_t* data, size_t size) {
    if (!data || size < 9 || data[0] != 0xAC || data[1] != 1) return false;
    const unsigned total = data[2], start = data[3], count = data[4];
    if (total > capacity || count > page_size || start + count > total ||
        size != 9U + count * 6U || (!count && (total || start))) return false;
    for (unsigned i = 0; i < count; ++i) if (data[9 + i * 6 + 3] & ~1U) return false;
    return true;
  }
  bool apply(const uint8_t* data, size_t size) {
    if (!valid(data, size)) return false;
    const uint32_t next = uint32_t(data[5]) | (uint32_t(data[6]) << 8) |
      (uint32_t(data[7]) << 16) | (uint32_t(data[8]) << 24);
    if (!data[2]) { reset(); generation = next; return true; }
    if (!active || generation != next || total != data[2]) {
      reset(); active = true; total = data[2]; generation = next;
    }
    for (unsigned i = 0; i < data[4]; ++i) {
      const unsigned index = data[3] + i, offset = 9 + i * 6;
      Item& item = items[index];
      item.addr = data[offset]; item.type = data[offset + 1]; item.code = data[offset + 2];
      item.flags = data[offset + 3]; item.value = uint16_t(data[offset + 4]) | (uint16_t(data[offset + 5]) << 8);
      seen[index / 8] |= uint8_t(1U << (index % 8));
    }
    while (available < total && (seen[available / 8] & (1U << (available % 8)))) ++available;
    return true;
  }
  void syncLegacy(uint8_t count, uint8_t n, uint8_t critical,
      const uint8_t* addr, const uint8_t* type, const uint8_t* code, const uint16_t* value) {
    if (!active) return;
    if (total != count || !count) { reset(); return; }
    for (unsigned i = 0; i < n && i < available; ++i) {
      const Item& item = items[i];
      if (item.addr != addr[i] || item.type != type[i] || item.code != code[i] ||
          item.value != value[i] || (item.flags != ((critical >> i) & 1U))) { reset(); return; }
    }
  }
};
}
