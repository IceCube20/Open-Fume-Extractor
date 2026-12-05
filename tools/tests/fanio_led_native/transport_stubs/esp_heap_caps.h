#pragma once
#include <Arduino.h>
constexpr unsigned MALLOC_CAP_INTERNAL=1,MALLOC_CAP_DMA=2;
inline void* heap_caps_calloc(size_t n,size_t size,unsigned caps){
  assert(caps==(MALLOC_CAP_INTERNAL|MALLOC_CAP_DMA));if(failHeap)return nullptr;
  void* p=calloc(n,size);if(p)++allocations;return p;
}
inline void heap_caps_free(void* p){if(p){assert(allocations);--allocations;free(p);}}
