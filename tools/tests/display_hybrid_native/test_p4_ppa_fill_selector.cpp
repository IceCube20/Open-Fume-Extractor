#include <cassert>
#include <cstdio>
#include <climits>
#include <initializer_list>
#include "../../benchmarks/P4PpaFillTrial.h"

TestGlobal test_global = {};
static unsigned original_calls;
static bool supported = true;
static int32_t original(lv_draw_unit_t*, lv_draw_task_t* task) {
  ++original_calls;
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
  return {{0, 0, w - 1, h - 1}, {0, 0, w - 1, h - 1},
          LV_DRAW_TASK_TYPE_FILL, nullptr, 0, 100};
}
int main() {
  using ofe_p4_fill_trial::Selector;
  Selector selector;
  assert(!selector.install());
  assert(!selector.select(0));
  lv_draw_unit_t ppa = {nullptr, "ESP_PPA", original};
  test_global.draw_info.unit_head = &ppa;
  assert(!selector.install());
  assert(ppa.evaluate_cb == original);
  lv_draw_unit_t sw = {nullptr, "SW", software};
  ppa.next = &sw;
  lv_draw_unit_t duplicate = {&ppa, "ESP_PPA", original};
  test_global.draw_info.unit_head = &duplicate;
  assert(!selector.install());
  test_global.draw_info.unit_head = &ppa;
  assert(selector.install());
  assert(selector.install());
  assert(ppa.evaluate_cb != original);
  assert(selector.threshold() == 2048);
  assert(!selector.select(65537));

  for (bool sw_first : {false, true}) {
    auto task = fill(64, 32);
    if (sw_first) software(&sw, &task);
    assert(ppa.evaluate_cb(&ppa, &task) == 0);
    assert(task.preference_score == 100);
    if (!sw_first) software(&sw, &task);
    assert(task.preferred_draw_unit_id == 1);
  }
  auto task = fill(2049, 1);
  assert(ppa.evaluate_cb(&ppa, &task) == 1);
  assert(task.preferred_draw_unit_id == 80);
  assert(selector.statistics().cpu == 2 && selector.statistics().ppa == 1);
  task = fill(800, 480);
  task.clip_area = {20, 20, 23, 23};
  assert(ppa.evaluate_cb(&ppa, &task) == 0);
  task = fill(800, 480);
  task.clip_area = {800, 0, 810, 20};
  assert(ppa.evaluate_cb(&ppa, &task) == 1);  // Empty: unchanged original selection.
  task.area = task.clip_area = {INT_MIN, INT_MIN, INT_MAX, INT_MAX};
  task.preference_score = 100;
  assert(ppa.evaluate_cb(&ppa, &task) == 1);  // No area overflow.

  for (int type : {LV_DRAW_TASK_TYPE_IMAGE, LV_DRAW_TASK_TYPE_LABEL}) {
    task = fill(1, 1);
    task.type = type;
    const auto count = selector.statistics().fills;
    assert(ppa.evaluate_cb(&ppa, &task) == (type == LV_DRAW_TASK_TYPE_IMAGE ? 1 : 0));
    assert(task.preferred_draw_unit_id == (type == LV_DRAW_TASK_TYPE_IMAGE ? 80 : 0));
    assert(selector.statistics().fills == count);
  }
  task = fill(1, 1);
  supported = false;
  assert(ppa.evaluate_cb(&ppa, &task) == 0);
  assert(task.preference_score == 100 && task.preferred_draw_unit_id == 0);
  supported = true;
  task.preferred_draw_unit_id = 42;
  task.preference_score = 60;
  assert(ppa.evaluate_cb(&ppa, &task) == 1);
  assert(task.preferred_draw_unit_id == 42 && task.preference_score == 60);

  assert(selector.select(0));
  assert(selector.statistics().fills == 0);
  task = fill(1, 1);
  assert(ppa.evaluate_cb(&ppa, &task) == 1);
  assert(task.preferred_draw_unit_id == 80 && selector.statistics().cpu == 0);
  assert(selector.statistics().at_most_512 == 1);
  assert(selector.select(65536));
  task = fill(256, 256);
  assert(ppa.evaluate_cb(&ppa, &task) == 0);
  task = fill(65537, 1);
  assert(ppa.evaluate_cb(&ppa, &task) == 1);

  uint32_t value = 77;
  for (const char* valid : {"0", "2048", "65536"}) assert(Selector::parse(valid, value));
  assert(value == 65536);
  for (const char* invalid : {"", "-1", "+1", "1.5", "65537", "429496729600", "0 ", " 0", "512x"}) {
    assert(!Selector::parse(invalid, value));
    assert(value == 65536);
  }
  assert(!Selector::parse(nullptr, value));
  assert(original_calls == 13);
  std::puts("PASS: PPA fill selection, original evaluator delegation, clipping, limits, SW ordering and fallback");
}
