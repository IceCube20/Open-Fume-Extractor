#include <atomic>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <type_traits>
#include <lvgl_private.h>

using TaskHandle_t = void*;
static int gui, worker;
static TaskHandle_t current_task = &gui;
TaskHandle_t xTaskGetCurrentTaskHandle() { return current_task; }
namespace ofe_p4_timing {
enum class Kind { Events };
static int timing;
int& recorder() { return timing; }
struct Scope { Scope(int&, Kind) {} };
}
#include "../../benchmarks/P4EventFastPath.inc.h"

const lv_obj_class_t lv_obj_class{1}, lv_label_class{2}, custom_class{3};
static unsigned delegated = 0;
extern "C" lv_result_t __real_lv_obj_send_event(lv_obj_t* obj, lv_event_code_t code, void* parameter) {
  ++delegated;
  if (!obj || !parameter) return LV_RESULT_INVALID;
  if (ofe_p4_events::candidate(code)) {
    if (obj->callbacks || obj->class_p == &custom_class) ++obj->pixels[0];
    return LV_RESULT_OK;
  }
  if (code == LV_EVENT_DRAW_MAIN) obj->pixels[1] ^= 0x13572468U;
  if (code == LV_EVENT_DRAW_MAIN_END) ++obj->pixels[2]; // Blur/compositing must still run.
  if (code == LV_EVENT_DRAW_POST) ++obj->pixels[3]; // Scrollbars and post borders.
  if (code == LV_EVENT_CLICKED) ++obj->pixels[4];
  return LV_RESULT_INVALID;
}

int main() {
  using namespace ofe_p4_events;
  int parameter = 0;
  lv_obj_t obj{&lv_obj_class};
  select(true);
  __wrap_lv_obj_send_event(&obj, LV_EVENT_DRAW_MAIN_BEGIN, &parameter);
  assert(delegated == 1); // No owner binding yet: fail closed.
  bindGui();
  reset();
  begin();
  uint32_t expected_skips = 0;
  unsigned cases = 0;
  for (const auto* cls : {&lv_obj_class, &lv_label_class, &custom_class}) {
    for (unsigned flags = 0; flags < 4; ++flags) {
      for (unsigned callbacks = 0; callbacks < 3; ++callbacks) {
        for (bool valid_parameter : {false, true}) {
          for (int c = 0; c <= 9; ++c) {
            const auto code = static_cast<lv_event_code_t>(c == 9 ? TEST_PREPROCESS : c);
            lv_obj_t reference{cls}, optimized{cls};
            reference.callbacks = optimized.callbacks = callbacks;
            reference.event_bubble = optimized.event_bubble = (flags & 1) != 0;
            reference.event_trickle = optimized.event_trickle = (flags & 2) != 0;
            void* arg = valid_parameter ? &parameter : nullptr;
            const auto expected = __real_lv_obj_send_event(&reference, code, arg);
            const bool skip = noOp(&optimized, code, arg);
            const unsigned before = delegated;
            const auto actual = __wrap_lv_obj_send_event(&optimized, code, arg);
            assert(actual == expected);
            assert(std::memcmp(reference.pixels, optimized.pixels, sizeof(reference.pixels)) == 0);
            assert(delegated == before + (skip ? 0 : 1));
            if (skip) ++expected_skips;
            ++cases;
          }
        }
      }
    }
  }
#if LV_USE_ASSERT_OBJ || LV_USE_PROFILER
  assert(expected_skips == 0);
#else
  assert(expected_skips == 6);
#endif
  assert(stats().skipped == expected_skips);
  assert(stats().forwarded + stats().skipped == cases);
  obj.callbacks = 1;
  auto before = delegated;
  __wrap_lv_obj_send_event(&obj, LV_EVENT_DRAW_POST_END, &parameter);
  assert(delegated == before + 1 && obj.pixels[0] == 1);
  obj.callbacks = 0; // Eligibility is read on every call, never cached.
  current_task = &worker;
  const auto snapshot = stats();
  before = delegated;
  __wrap_lv_obj_send_event(&obj, LV_EVENT_DRAW_MAIN_BEGIN, &parameter);
  assert(delegated == before + 1 && stats().skipped == snapshot.skipped && stats().forwarded == snapshot.forwarded);
  current_task = &gui;
  end();
  select(false);
  before = delegated;
  assert(__wrap_lv_obj_send_event(&obj, LV_EVENT_DRAW_MAIN_END, &parameter) == LV_RESULT_INVALID);
  assert(delegated == before + 1 && obj.pixels[2] == 1);
  assert(__wrap_lv_obj_send_event(nullptr, LV_EVENT_DRAW_MAIN_BEGIN, &parameter) == LV_RESULT_INVALID);
  std::printf("PASS: %u event cases; draw/blur/scrollbar/input effects and results match; callbacks, custom classes, flags and non-GUI tasks forwarded\n", cases);
}
