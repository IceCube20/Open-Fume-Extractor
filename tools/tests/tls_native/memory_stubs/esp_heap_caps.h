#pragma once
#include <cassert>
#include <cstdlib>
#include <map>
#include <utility>
#include <cstdint>
constexpr uint32_t MALLOC_CAP_INTERNAL=1,MALLOC_CAP_SPIRAM=2,MALLOC_CAP_8BIT=4;
inline size_t psram_total=32*1024*1024;
inline bool external_failure=false;
inline size_t internal_calls=0,external_calls=0;
inline std::map<void*,std::pair<size_t,uint32_t>> allocations;
inline size_t heap_caps_get_total_size(uint32_t caps){assert(caps==(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));return psram_total;}
inline void* heap_caps_calloc(size_t n,size_t size,uint32_t caps){
  if(caps&MALLOC_CAP_SPIRAM){++external_calls;if(external_failure)return nullptr;}else ++internal_calls;
  void* p=std::calloc(n,size);if(p)allocations[p]={n*size,caps};return p;
}
inline void heap_caps_free(void* p){allocations.erase(p);std::free(p);}
