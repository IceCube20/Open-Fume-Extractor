#include <cassert>
#include <climits>
#include <cstdio>
#include "../../../Module/DisplayModule_P4_800x480/src/OfeP4FillSelector.h"

#if OFE_P4_PPA
TestGlobal test_global = {};
static bool supported = true;
static int32_t original(lv_draw_unit_t*, lv_draw_task_t* task) {
  if (!supported || task->type == LV_DRAW_TASK_TYPE_LABEL) return 0;
  if (task->preference_score > 70) {
    task->preference_score = 70;
    task->preferred_draw_unit_id = 80;
  }
  return 1;
}
static int32_t software(lv_draw_unit_t*, lv_draw_task_t* task) {
  if (task->preference_score >= 100) task->preferred_draw_unit_id = 1;
  return 0;
}
static lv_draw_task_t fill(int32_t w, int32_t h) {
  return {{0, 0, w - 1, h - 1}, {0, 0, w - 1, h - 1}, LV_DRAW_TASK_TYPE_FILL, nullptr, 0, 100};
}
#endif
int main() {
  OfeP4FillSelector selector;
#if OFE_P4_PPA
  static_assert(sizeof(selector) == sizeof(void*), "No trial counters or runtime selection in normal firmware");
  assert(!selector.install());
  lv_draw_unit_t ppa = {nullptr, "ESP_PPA", original};
  test_global.draw_info.unit_head = &ppa;
  assert(!selector.install() && ppa.evaluate_cb == original);
  lv_draw_unit_t sw = {nullptr, "SW", software};
  ppa.next = &sw;
  assert(selector.install() && selector.install());
  auto task = fill(256, 256);
  assert(ppa.evaluate_cb(&ppa, &task) == 0);
  software(&sw, &task);
  assert(task.preferred_draw_unit_id == 1 && task.preference_score == 100);
  task = fill(1, 1);
  software(&sw, &task);
  assert(ppa.evaluate_cb(&ppa, &task) == 0 && task.preferred_draw_unit_id == 1);
  task = fill(65537, 1);
  assert(ppa.evaluate_cb(&ppa, &task) == 1 && task.preferred_draw_unit_id == 80);
  task = fill(2000, 2000);
  task.clip_area = {10, 10, 25, 25};
  assert(ppa.evaluate_cb(&ppa, &task) == 0 && task.preferred_draw_unit_id == 0);
  task = fill(1, 1);
  task.area = task.clip_area = {INT_MIN, INT_MIN, INT_MAX, INT_MAX};
  assert(ppa.evaluate_cb(&ppa, &task) == 1);
  task = fill(1, 1);
  task.type = LV_DRAW_TASK_TYPE_IMAGE;
  assert(ppa.evaluate_cb(&ppa, &task) == 1 && task.preferred_draw_unit_id == 80);
  task = fill(1, 1);
  supported = false;
  assert(ppa.evaluate_cb(&ppa, &task) == 0 && task.preference_score == 100);
  supported = true;
  task.preferred_draw_unit_id = 42;
  task.preference_score = 60;
  assert(ppa.evaluate_cb(&ppa, &task) == 1 && task.preferred_draw_unit_id == 42);
  std::puts("PASS: production cutoff 65536, SW ordering, clipping, overflow, PPA image selection and original fallback");
#else
  assert(selector.install());
  std::puts("PASS: production software-only renderer has no PPA dependency");
#endif
}
