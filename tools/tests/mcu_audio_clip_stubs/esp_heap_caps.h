#pragma once
#include <cstdlib>
#include <map>
#include <cassert>
#define MALLOC_CAP_SPIRAM 1
#define MALLOC_CAP_8BIT 2
namespace fake_audio { inline bool fail_alloc = false; inline std::map<void*, size_t> allocations; }
inline void* heap_caps_malloc(size_t size, unsigned caps) {
  assert(caps == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (fake_audio::fail_alloc) return nullptr;
  auto* p = std::malloc(size); if (p) fake_audio::allocations[p] = size; return p;
}
inline void heap_caps_free(void* p) {
  if (!p) return;
  assert(fake_audio::allocations.erase(p) == 1); std::free(p);
}
