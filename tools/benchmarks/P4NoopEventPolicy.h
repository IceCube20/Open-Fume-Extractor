#pragma once
#include <lvgl_private.h>

#if LVGL_VERSION_MAJOR != 9 || LVGL_VERSION_MINOR != 6 || LVGL_VERSION_PATCH != 0
#error "Review the no-op event policy for the selected LVGL version"
#endif

namespace ofe_p4_events {
inline bool candidate(lv_event_code_t event) {
  return event == LV_EVENT_DRAW_MAIN_BEGIN || event == LV_EVENT_DRAW_POST_BEGIN ||
         event == LV_EVENT_DRAW_POST_END;
}

inline bool noOp(lv_obj_t* obj, lv_event_code_t event, void* parameter) {
#if LV_USE_ASSERT_OBJ || LV_USE_PROFILER || (LV_USE_LOG && LV_LOG_TRACE_EVENT)
  (void)obj; (void)event; (void)parameter;
  return false;
#else
  if (!candidate(event) || !obj || !parameter) return false;
  // Exact classes only: subclasses can implement their own drawing hooks.
  if (obj->class_p != &lv_obj_class && obj->class_p != &lv_label_class) return false;
  if (obj->event_bubble || obj->event_trickle) return false;
  // No cached eligibility: newly installed/preprocess/ALL callbacks take effect
  // immediately, even when they are unrelated to drawing.
  return lv_obj_get_event_count(obj) == 0;
#endif
}
}
