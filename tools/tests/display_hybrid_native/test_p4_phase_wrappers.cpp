#include <cassert>
#include <cstdio>
#include <lvgl_private.h>
#include "P4PhaseRecorder.h"

struct Clock {
  static uint32_t time, calls;
  static uint32_t now() { ++calls; return time; }
};
uint32_t Clock::time = 0;
uint32_t Clock::calls = 0;
namespace ofe_p4_timing {
using Timing = Recorder<Clock>;
using Scope = Timing::Scope;
Timing& recorder() { static Timing instance; return instance; }
}
#include "../../benchmarks/P4PhaseWrappers.inc.h"

static lv_obj_t obj = {19};
static lv_layer_t layer = {23};
static lv_draw_task_t task = {29};
static lv_draw_buf_t buffer = {31};
static lv_area_t area = {1, 2, 3, 4};
static unsigned delegated = 0;
static unsigned char block[16] = {0xA5};
static void observed() { ++delegated; Clock::time += 10; }

extern "C" void __real_lv_obj_update_layout(const lv_obj_t* ptr) { assert(ptr == &obj); observed(); }
extern "C" lv_draw_task_t* __real_lv_draw_add_task(lv_layer_t* ptr, const lv_area_t* a, lv_draw_task_type_t type) {
  assert(ptr == &layer && a == &area && type == TEST_FILL); observed(); return &task;
}
extern "C" void __real_lv_draw_finalize_task_creation(lv_layer_t* ptr, lv_draw_task_t* t) {
  assert(ptr == &layer && t == &task); observed();
}
extern "C" void __real_lv_draw_dispatch(void) { observed(); }
extern "C" void __real_lv_draw_buf_flush_cache(const lv_draw_buf_t* ptr, const lv_area_t* a) {
  assert(ptr == &buffer && a == &area); observed();
}
extern "C" void __real_lv_draw_buf_invalidate_cache(const lv_draw_buf_t* ptr, const lv_area_t* a) {
  assert(ptr == &buffer && a == &area); observed();
}
extern "C" lv_result_t __real_lv_obj_send_event(lv_obj_t* ptr, lv_event_code_t event, void* data) {
  assert(ptr == &obj && event == TEST_EVENT && data == block); observed(); return LV_RESULT_INVALID;
}
extern "C" void* __real_lv_malloc(size_t size) { assert(size == 17); observed(); return block; }
extern "C" void* __real_lv_malloc_zeroed(size_t size) { assert(size == 18); observed(); return nullptr; }
extern "C" void* __real_lv_realloc(void* ptr, size_t size) {
  assert(ptr == block && size == 19); observed(); return nullptr;
}
extern "C" void __real_lv_free(void* ptr) { assert(ptr == block); observed(); }

static void exercise() {
  __wrap_lv_obj_update_layout(&obj);
  assert(__wrap_lv_draw_add_task(&layer, &area, TEST_FILL) == &task);
  __wrap_lv_draw_finalize_task_creation(&layer, &task);
  __wrap_lv_draw_dispatch();
  __wrap_lv_draw_buf_flush_cache(&buffer, &area);
  __wrap_lv_draw_buf_invalidate_cache(&buffer, &area);
  assert(__wrap_lv_obj_send_event(&obj, TEST_EVENT, block) == LV_RESULT_INVALID);
  assert(__wrap_lv_malloc(17) == block);
  assert(__wrap_lv_malloc_zeroed(18) == nullptr);
  assert(__wrap_lv_realloc(block, 19) == nullptr);
  __wrap_lv_free(block);
}
int main() {
  using namespace ofe_p4_timing;
  static_assert(Timing::max_depth == 32, "Phase nesting guard");
  exercise();
  assert(delegated == 11 && Clock::calls == 0);
  recorder().begin(true);
  {
    Scope handler(recorder(), Kind::Handler);
    exercise();
  }
  recorder().stop();
  assert(recorder().valid() && recorder().outsideCalls() == 0);
  assert(delegated == 22);
  assert(recorder().sample(Kind::Handler).inclusive_us == 110);
  assert(recorder().sample(Kind::Memory).exclusive_us == 40);
  uint64_t partition = 0;
  for (uint8_t i = 0; i < static_cast<uint8_t>(Kind::Count); ++i) {
    const Kind kind = static_cast<Kind>(i);
    assert(Timing::name(kind)[0]);
    partition += recorder().sample(kind).exclusive_us;
  }
  assert(partition == 110 && obj.value == 19 && layer.value == 23 && block[0] == 0xA5);
  const auto clocks = Clock::calls;
  recorder().begin(false);
  exercise();
  assert(delegated == 33 && Clock::calls == clocks);
  std::puts("PASS: eleven phase wrappers preserve pointers, sizes, result codes and allocation failures; exclusive partition and zero disabled clocks");
}
