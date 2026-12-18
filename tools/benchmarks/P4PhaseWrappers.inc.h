#pragma once
#include <lvgl_private.h>
#include <type_traits>

// Only external linker references are intercepted. Same-TU calls remain in the
// surrounding phase; exclusive times still form a non-overlapping partition.
#define OFE_PHASE_WRAP(result, function, parameters, arguments, category) \
  extern "C" result __real_##function parameters; \
  extern "C" result __wrap_##function parameters { \
    ofe_p4_timing::Scope scope(ofe_p4_timing::recorder(), ofe_p4_timing::Kind::category); \
    return __real_##function arguments; \
  } \
  static_assert(std::is_same<decltype(&function), decltype(&__wrap_##function)>::value, "LVGL phase ABI changed");

OFE_PHASE_WRAP(void, lv_obj_update_layout,
  (const lv_obj_t* obj), (obj), Layout)
OFE_PHASE_WRAP(lv_draw_task_t*, lv_draw_add_task,
  (lv_layer_t* layer, const lv_area_t* area, lv_draw_task_type_t type), (layer, area, type), TaskAdd)
OFE_PHASE_WRAP(void, lv_draw_finalize_task_creation,
  (lv_layer_t* layer, lv_draw_task_t* task), (layer, task), TaskFinalize)
OFE_PHASE_WRAP(void, lv_draw_dispatch,
  (void), (), Dispatch)
OFE_PHASE_WRAP(void, lv_draw_buf_flush_cache,
  (const lv_draw_buf_t* buffer, const lv_area_t* area), (buffer, area), CacheFlush)
OFE_PHASE_WRAP(void, lv_draw_buf_invalidate_cache,
  (const lv_draw_buf_t* buffer, const lv_area_t* area), (buffer, area), CacheInvalidate)
OFE_PHASE_WRAP(lv_result_t, lv_obj_send_event,
  (lv_obj_t* obj, lv_event_code_t event, void* parameter), (obj, event, parameter), Events)
OFE_PHASE_WRAP(void*, lv_malloc,
  (size_t size), (size), Memory)
OFE_PHASE_WRAP(void*, lv_malloc_zeroed,
  (size_t size), (size), Memory)
OFE_PHASE_WRAP(void*, lv_realloc,
  (void* data, size_t size), (data, size), Memory)
OFE_PHASE_WRAP(void, lv_free,
  (void* data), (data), Memory)

#undef OFE_PHASE_WRAP
