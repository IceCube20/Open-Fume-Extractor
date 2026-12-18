#pragma once
#include <cstdlib>
constexpr int MALLOC_CAP_SPIRAM = 1, MALLOC_CAP_8BIT = 2;
extern bool allocation_fails;
extern unsigned allocations, frees;
inline void* heap_caps_malloc(size_t n, int caps) {
  if (caps != (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)) std::abort();
  ++allocations;
  return allocation_fails ? nullptr : std::malloc(n);
}
inline void heap_caps_free(void* p) { if (p) ++frees; std::free(p); }
