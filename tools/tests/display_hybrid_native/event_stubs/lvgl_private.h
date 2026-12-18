#pragma once
#include <cstdint>
#define LVGL_VERSION_MAJOR 9
#define LVGL_VERSION_MINOR 6
#define LVGL_VERSION_PATCH 0
#ifndef LV_USE_ASSERT_OBJ
#define LV_USE_ASSERT_OBJ 0
#endif
#ifndef LV_USE_PROFILER
#define LV_USE_PROFILER 0
#endif
#define LV_USE_LOG 0
#define LV_LOG_TRACE_EVENT 0
struct lv_obj_class_t { int tag; };
extern const lv_obj_class_t lv_obj_class, lv_label_class;
struct lv_obj_t {
  const lv_obj_class_t* class_p;
  bool event_bubble = false, event_trickle = false;
  unsigned callbacks = 0;
  uint32_t pixels[5] = {};
};
enum lv_event_code_t {
  LV_EVENT_DRAW_MAIN_BEGIN, LV_EVENT_DRAW_POST_BEGIN, LV_EVENT_DRAW_POST_END,
  LV_EVENT_DRAW_MAIN, LV_EVENT_DRAW_MAIN_END, LV_EVENT_DRAW_POST,
  LV_EVENT_CLICKED, LV_EVENT_DELETE, LV_EVENT_STYLE_CHANGED, TEST_PREPROCESS = 0x8000
};
enum lv_result_t { LV_RESULT_OK, LV_RESULT_INVALID };
inline uint32_t lv_obj_get_event_count(lv_obj_t* obj) { return obj->callbacks; }
extern "C" lv_result_t lv_obj_send_event(lv_obj_t*, lv_event_code_t, void*);
