#pragma once
#include <stdint.h>
#define LVGL_VERSION_MAJOR 9
#define LVGL_VERSION_MINOR 6
#define LVGL_VERSION_PATCH 0
#define LV_OS_NONE 0
#define LV_USE_OS LV_OS_NONE
#define LV_USE_PPA 1
#define LV_USE_DRAW_SW 1
struct lv_area_t { int32_t x1, y1, x2, y2; };
enum { LV_DRAW_TASK_TYPE_FILL, LV_DRAW_TASK_TYPE_IMAGE, LV_DRAW_TASK_TYPE_LABEL };
struct lv_draw_task_t {
  lv_area_t area, clip_area;
  int type;
  void* draw_dsc;
  uint8_t preferred_draw_unit_id, preference_score;
};
struct lv_draw_unit_t {
  lv_draw_unit_t* next;
  const char* name;
  int32_t (*evaluate_cb)(lv_draw_unit_t*, lv_draw_task_t*);
};
struct TestGlobal { struct { lv_draw_unit_t* unit_head; } draw_info; };
extern TestGlobal test_global;
#define LV_GLOBAL_DEFAULT() (&test_global)
