#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <list>

#define LV_PROFILER_REFR_BEGIN
#define LV_PROFILER_REFR_END
#define LV_DRAW_TRANSFORM_USE_MATRIX 0
constexpr int LV_DISPLAY_RENDER_MODE_DIRECT = 1, LV_DISPLAY_RENDER_MODE_FULL = 2;
struct lv_area_t { int32_t x1, y1, x2, y2; };
struct lv_ll_t { std::list<lv_area_t*> items; };
struct lv_draw_buf_t { uint16_t* data; };
struct Display {
  int render_mode = LV_DISPLAY_RENDER_MODE_DIRECT;
  lv_draw_buf_t *buf_act, *buf_1, *buf_2, *buf_3;
  lv_ll_t sync_areas;
  uint16_t inv_p = 0;
  bool inv_area_joined[4]{}, syncing = false, syncing_last = false;
  lv_area_t inv_areas[4]{};
  void (*sync_cb)() = nullptr;
};
static Display* disp_refr;
static unsigned copies = 0, waits = 0;
static bool lv_display_is_double_buffered(Display* d) { return d->buf_2 != nullptr; }
static bool lv_ll_is_empty(lv_ll_t* l) { return l->items.empty(); }
static lv_area_t* lv_ll_get_head(lv_ll_t* l) { return l->items.empty() ? nullptr : l->items.front(); }
static lv_area_t* lv_ll_get_tail(lv_ll_t* l) { return l->items.empty() ? nullptr : l->items.back(); }
static lv_area_t* lv_ll_get_next(lv_ll_t* l, void* item) {
  auto it = std::find(l->items.begin(), l->items.end(), item);
  assert(it != l->items.end()); ++it;
  return it == l->items.end() ? nullptr : *it;
}
static void lv_ll_remove(lv_ll_t* l, void* item) { l->items.remove(static_cast<lv_area_t*>(item)); }
static void lv_free(void* item) { delete static_cast<lv_area_t*>(item); }
static void lv_ll_clear(lv_ll_t* l) { for (auto* p : l->items) delete p; l->items.clear(); }
static lv_area_t* lv_ll_ins_prev(lv_ll_t*, void*) { assert(false && "fixture expects full invalidation"); return nullptr; }
static int8_t lv_area_diff(lv_area_t*, const lv_area_t* sync, const lv_area_t* invalid) {
  // The actual production refresh receives a full-screen invalidation. In this
  // fixture its subtraction is empty for every prior sync rectangle.
  assert(invalid->x1 <= sync->x1 && invalid->y1 <= sync->y1 && invalid->x2 >= sync->x2 && invalid->y2 >= sync->y2);
  return 0;
}
static bool lv_area_intersect(lv_area_t* result, const lv_area_t* a, const lv_area_t* b) {
  *result = {std::max(a->x1,b->x1),std::max(a->y1,b->y1),std::min(a->x2,b->x2),std::min(a->y2,b->y2)};
  return result->x1 <= result->x2 && result->y1 <= result->y2;
}
static void wait_for_flushing(Display*) { ++waits; }
static void wait_for_syncing(Display*) { assert(false); }
static void call_sync_cb(Display*, lv_area_t*) { assert(false); }
static uint32_t lv_display_get_horizontal_resolution(Display*) { return 4; }
static uint32_t lv_display_get_vertical_resolution(Display*) { return 3; }
static void lv_draw_buf_copy(lv_draw_buf_t* dst, const lv_area_t* area, lv_draw_buf_t* src, const lv_area_t*) {
  assert(waits);
  ++copies;
  for (int32_t y=area->y1;y<=area->y2;++y) for (int32_t x=area->x1;x<=area->x2;++x)
    dst->data[y*4+x] = src->data[y*4+x];
}
#include "lvgl_refr_sync_areas.inc.h"

int main() {
  std::array<uint16_t,12> a{}, b{}, c{};
  for (uint16_t i=0;i<12;++i) c[i]=uint16_t(11-i); // Last FULL frame is physically rotated.
  lv_draw_buf_t ba{a.data()}, bb{b.data()}, bc{c.data()};
  Display display;
  display.buf_act=&ba; display.buf_1=&ba; display.buf_2=&bb; display.buf_3=&bc;
  disp_refr=&display;
  display.sync_areas.items.push_back(new lv_area_t{1,0,2,2});
  display.render_mode=LV_DISPLAY_RENDER_MODE_FULL;
  refr_sync_areas();
  assert(copies==0 && display.sync_areas.items.size()==1); // FULL leaves old DIRECT sync areas.
  display.render_mode=LV_DISPLAY_RENDER_MODE_DIRECT;
  display.inv_p=1;
  display.inv_areas[0]={0,0,3,2};
  refr_sync_areas();
  assert(copies==0 && display.sync_areas.items.empty()); // Full invalidation excludes rotated copies.
  for (uint16_t i=0;i<12;++i) a[i]=i; // The forced complete DIRECT redraw, in native orientation.
  display.buf_act=&bb;
  display.inv_p=0;
  display.sync_areas.items.push_back(new lv_area_t{0,0,3,2});
  refr_sync_areas();
  assert(copies==2 && a==b && b==c); // Both remaining buffers get the canonical, unrotated image.
  assert(display.sync_areas.items.empty());
  std::cout << "PASS: installed LVGL sync implementation FULL->DIRECT discards stale rotated regions and repairs triple buffers\n";
}
