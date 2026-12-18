#pragma once
#include <stddef.h>
#include <stdint.h>
struct lv_obj_t { int value; };
struct lv_layer_t { int value; };
struct lv_area_t { int x1, y1, x2, y2; };
struct lv_draw_buf_t { int value; };
struct lv_draw_task_t { int value; };
enum lv_draw_task_type_t { TEST_FILL = 2 };
enum lv_event_code_t { TEST_EVENT = 7 };
enum lv_result_t { LV_RESULT_OK, LV_RESULT_INVALID };
extern "C" {
void lv_obj_update_layout(const lv_obj_t*);
lv_draw_task_t* lv_draw_add_task(lv_layer_t*, const lv_area_t*, lv_draw_task_type_t);
void lv_draw_finalize_task_creation(lv_layer_t*, lv_draw_task_t*);
void lv_draw_dispatch(void);
void lv_draw_buf_flush_cache(const lv_draw_buf_t*, const lv_area_t*);
void lv_draw_buf_invalidate_cache(const lv_draw_buf_t*, const lv_area_t*);
lv_result_t lv_obj_send_event(lv_obj_t*, lv_event_code_t, void*);
void* lv_malloc(size_t);
void* lv_malloc_zeroed(size_t);
void* lv_realloc(void*, size_t);
void lv_free(void*);
}
