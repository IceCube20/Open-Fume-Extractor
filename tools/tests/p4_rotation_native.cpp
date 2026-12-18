#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>
#include "OfeP4Rotation.h"
#define IRAM_ATTR
#include "p4_rotation_reference.inc.h"
#undef IRAM_ATTR

static void check(uint32_t count, size_t offset, uint16_t mask) {
  const size_t prefix = 19 + offset, suffix = 23;
  std::vector<uint16_t> input(prefix + count + suffix, 0xA55A);
  uint32_t seed = count * 1664525U + uint32_t(offset);
  for (uint32_t i = 0; i < count; ++i) {
    seed = seed * 1664525U + 1013904223U;
    input[prefix + i] = uint16_t(seed >> 16);
  }
  auto expected = input;
  std::reverse(expected.begin() + prefix, expected.begin() + prefix + count);
  for (uint32_t i = 0; i < count; ++i) expected[prefix + i] ^= mask;
  auto reference = input, blocked = input;
  rotate_rgb565_180_inplace(reference.data() + prefix, count, mask);
  ofe_p4_rotation::blocked(blocked.data() + prefix, count, mask);
  assert(reference == expected && blocked == expected);
  // Check reversal/masking twice, and both untouched guard regions.
  ofe_p4_rotation::blocked(blocked.data() + prefix, count, mask);
  assert(blocked == input);
}

int main() {
  static_assert(ofe_p4_rotation::scratchBytes == 1024, "Fixed one-KiB workspace");
  assert(reinterpret_cast<uintptr_t>(ofe_p4_rotation::scratch) % 128 == 0);
  ofe_p4_rotation::blocked(nullptr, 384000);
  const std::array<uint32_t, 29> sizes{{
    0, 1, 2, 3, 7, 8, 15, 16, 63, 64, 127, 128, 255, 256, 257,
    511, 512, 513, 767, 768, 1023, 1024, 1025, 8191, 8192, 8193,
    383999, 384000, 384001
  }};
  unsigned cases = 0;
  for (uint32_t size : sizes)
    for (size_t offset = 0; offset < 8; ++offset)
      for (uint16_t mask : std::array<uint16_t, 4>{{0, 0xFFFF, 0x55AA, 1}}) {
        check(size, offset, mask);
        ++cases;
      }
  bool fast = false;
  assert(ofe_p4_rotation::parse("fast", fast) && fast);
  assert(ofe_p4_rotation::parse("reference", fast) && !fast);
  assert(ofe_p4_rotation::parse(" \tfast", fast) && fast);
  for (const char* invalid : std::array<const char*, 7>{{nullptr, "", "fast ", "reference extra", "FAST", "180", "0"}}) {
    fast = true;
    assert(!ofe_p4_rotation::parse(invalid, fast) && fast);
  }
  std::cout << "PASS: " << cases << " pixel-identical scalar/blocked/golden cases, guards, masks, alignment and CLI parser\n";
}
