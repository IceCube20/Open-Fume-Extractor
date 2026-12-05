#pragma once
#include <stddef.h>
#include <stdint.h>
#include <esp_heap_caps.h>
#include <mbedtls/platform.h>

namespace ofe_web_tls_memory {
constexpr size_t ExternalThreshold = 4096;
inline void* allocate(size_t count, size_t size) {
  if (!count || !size || count > SIZE_MAX / size) return nullptr;
  const uint32_t caps = count * size >= ExternalThreshold
    ? MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT : MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
  // No large-allocation fallback into the internal control/task reserve.
  return heap_caps_calloc(count, size, caps);
}
inline void release(void* memory) { heap_caps_free(memory); }
inline bool configure() {
  if (heap_caps_get_total_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) == 0) return false;
  return mbedtls_platform_set_calloc_free(allocate, release) == 0;
}
}
