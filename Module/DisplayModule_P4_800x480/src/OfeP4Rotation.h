#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#if defined(IRAM_ATTR)
#define OFE_P4_ROTATION_IRAM IRAM_ATTR
#else
#define OFE_P4_ROTATION_IRAM
#endif
#if defined(DRAM_ATTR)
#define OFE_P4_ROTATION_DRAM DRAM_ATTR
#else
#define OFE_P4_ROTATION_DRAM
#endif
#if defined(__GNUC__)
#define OFE_P4_ROTATION_NOINLINE __attribute__((noinline))
#elif defined(_MSC_VER)
#define OFE_P4_ROTATION_NOINLINE __declspec(noinline)
#else
#define OFE_P4_ROTATION_NOINLINE
#endif

namespace ofe_p4_rotation {
constexpr size_t blockBytes = 512;
constexpr size_t blockPixels = blockBytes / sizeof(uint16_t);
constexpr size_t blockWords = blockBytes / sizeof(uint32_t);
// GUI owner only. Fixed internal SRAM, never a full-frame scratch allocation.
alignas(128) static uint32_t scratch[2][blockWords] OFE_P4_ROTATION_DRAM;
constexpr size_t scratchBytes = sizeof(scratch);
static_assert(sizeof(uint16_t) == 2 && sizeof(uint32_t) == 4, "RGB565 word layout required");
static_assert(blockBytes % 128 == 0, "Whole P4 cache lines required");

inline bool parse(const char* arg, bool& fast) {
  if (!arg) return false;
  while (*arg == ' ' || *arg == '\t') ++arg;
  if (!strcmp(arg, "fast")) { fast = true; return true; }
  if (!strcmp(arg, "reference")) { fast = false; return true; }
  return false;
}

static OFE_P4_ROTATION_NOINLINE void OFE_P4_ROTATION_IRAM blocked(
    uint16_t* pixels, uint32_t count, uint16_t xor_mask = 0) {
  if (!pixels || !count) return;
  uint32_t lo = 0, remaining = count;
  const uint32_t mask = uint32_t(xor_mask) | (uint32_t(xor_mask) << 16);
  while (remaining >= 2U * blockPixels) {
    const uint32_t hi = lo + remaining - uint32_t(blockPixels);
    memcpy(scratch[0], pixels + lo, blockBytes);
    memcpy(scratch[1], pixels + hi, blockBytes);
    // Both source blocks are captured before either PSRAM region is overwritten.
    for (size_t i = 0; i < blockWords; ++i) {
      const uint32_t a = scratch[0][i], b = scratch[1][blockWords - 1U - i];
      scratch[0][i] = ((b << 16) | (b >> 16)) ^ mask;
      scratch[1][blockWords - 1U - i] = ((a << 16) | (a >> 16)) ^ mask;
    }
    memcpy(pixels + lo, scratch[0], blockBytes);
    memcpy(pixels + hi, scratch[1], blockBytes);
    lo += uint32_t(blockPixels);
    remaining -= uint32_t(2U * blockPixels);
  }
  // Handles arbitrary test/tile lengths, including an odd central pixel.
  uint32_t hi = lo + remaining;
  while (hi > lo + 1U) {
    --hi;
    const uint16_t a = pixels[lo], b = pixels[hi];
    pixels[lo++] = b ^ xor_mask;
    pixels[hi] = a ^ xor_mask;
  }
  if (hi > lo && xor_mask) pixels[lo] ^= xor_mask;
}
}

#undef OFE_P4_ROTATION_IRAM
#undef OFE_P4_ROTATION_DRAM
#undef OFE_P4_ROTATION_NOINLINE
