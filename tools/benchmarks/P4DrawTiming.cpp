#include "P4DrawTiming.h"
#include <draw/sw/lv_draw_sw.h>
#include <type_traits>
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace ofe_p4_timing {
static std::atomic<TaskHandle_t> owner{nullptr};
Timing& recorder() { static Timing instance; return instance; }
void begin(bool enabled) {
  owner.store(xTaskGetCurrentTaskHandle(), std::memory_order_relaxed);
  recorder().begin(enabled);
}
bool onOwnerTask() {
  const TaskHandle_t task = owner.load(std::memory_order_relaxed);
  return task && task == xTaskGetCurrentTaskHandle();
}
}

#define OFE_TIMED_DRAW3(function, descriptor, category) \
  extern "C" void __real_##function(lv_draw_task_t*, descriptor, const lv_area_t*); \
  extern "C" void __wrap_##function(lv_draw_task_t* task, descriptor dsc, const lv_area_t* area) { \
    ofe_p4_timing::Scope scope(ofe_p4_timing::recorder(), ofe_p4_timing::Kind::category); \
    __real_##function(task, dsc, area); \
  } \
  static_assert(std::is_same<decltype(&function), decltype(&__wrap_##function)>::value, "LVGL draw ABI changed");

#define OFE_TIMED_DRAW2(function, descriptor, category) \
  extern "C" void __real_##function(lv_draw_task_t*, descriptor); \
  extern "C" void __wrap_##function(lv_draw_task_t* task, descriptor dsc) { \
    ofe_p4_timing::Scope scope(ofe_p4_timing::recorder(), ofe_p4_timing::Kind::category); \
    __real_##function(task, dsc); \
  } \
  static_assert(std::is_same<decltype(&function), decltype(&__wrap_##function)>::value, "LVGL draw ABI changed");

OFE_TIMED_DRAW3(lv_draw_sw_fill, lv_draw_fill_dsc_t*, Fill)
OFE_TIMED_DRAW3(lv_draw_sw_label, const lv_draw_label_dsc_t*, Label)
OFE_TIMED_DRAW3(lv_draw_sw_letter, const lv_draw_letter_dsc_t*, Letter)
OFE_TIMED_DRAW3(lv_draw_sw_border, const lv_draw_border_dsc_t*, Border)
OFE_TIMED_DRAW3(lv_draw_sw_box_shadow, const lv_draw_box_shadow_dsc_t*, Shadow)
OFE_TIMED_DRAW3(lv_draw_sw_image, const lv_draw_image_dsc_t*, Image)
OFE_TIMED_DRAW3(lv_draw_sw_layer, const lv_draw_image_dsc_t*, Layer)
OFE_TIMED_DRAW3(lv_draw_sw_arc, const lv_draw_arc_dsc_t*, Arc)
OFE_TIMED_DRAW3(lv_draw_sw_blur, const lv_draw_blur_dsc_t*, Blur)
OFE_TIMED_DRAW2(lv_draw_sw_line, const lv_draw_line_dsc_t*, Line)
OFE_TIMED_DRAW2(lv_draw_sw_triangle, const lv_draw_triangle_dsc_t*, Triangle)
OFE_TIMED_DRAW2(lv_draw_sw_mask_rect, const lv_draw_mask_rect_dsc_t*, Mask)

#undef OFE_TIMED_DRAW3
#undef OFE_TIMED_DRAW2
