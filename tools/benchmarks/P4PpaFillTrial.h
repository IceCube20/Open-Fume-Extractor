#pragma once
#include <lvgl.h>
#include <lvgl_private.h>
#include <stdint.h>
#include <string.h>

#if LVGL_VERSION_MAJOR != 9 || LVGL_VERSION_MINOR != 6 || LVGL_VERSION_PATCH != 0
#error "PPA fill trial requires the reviewed LVGL 9.6.0 evaluator ABI"
#endif
#if LV_USE_OS != LV_OS_NONE || !LV_USE_PPA || !LV_USE_DRAW_SW
#error "PPA fill trial requires synchronous PPA and software draw units"
#endif

namespace ofe_p4_fill_trial {

struct Statistics {
  uint32_t fills = 0;
  uint32_t cpu = 0;
  uint32_t ppa = 0;
  uint32_t at_most_512 = 0;
  uint32_t at_most_2048 = 0;
  uint32_t at_most_8192 = 0;
};

// All access, including CLI selection, must hold the display GUI lock.
class Selector {
 public:
  bool install() {
    if (original_) return true;
    lv_draw_unit_t* ppa = nullptr;
    bool software = false;
    for (lv_draw_unit_t* u = LV_GLOBAL_DEFAULT()->draw_info.unit_head; u; u = u->next) {
      if (u->name && !strcmp(u->name, "ESP_PPA")) {
        if (ppa) return false;
        ppa = u;
      }
      if (u->name && !strcmp(u->name, "SW") && u->evaluate_cb) software = true;
    }
    if (!ppa || !ppa->evaluate_cb || !software || active()) return false;
    original_ = ppa->evaluate_cb;
    active() = this;
    ppa->evaluate_cb = evaluate;
    return true;
  }

  bool select(uint32_t pixels) {
    if (!original_ || pixels > 65536U) return false;
    threshold_ = pixels;
    reset();
    return true;
  }
  bool installed() const { return original_ != nullptr; }
  uint32_t threshold() const { return threshold_; }
  Statistics statistics() const { return stats_; }
  void reset() { stats_ = Statistics(); }

  static bool parse(const char* text, uint32_t& result) {
    if (!text || !*text) return false;
    uint32_t value = 0;
    for (const char* p = text; *p; ++p) {
      if (*p < '0' || *p > '9') return false;
      const uint32_t digit = static_cast<uint32_t>(*p - '0');
      if (value > (65536U - digit) / 10U) return false;
      value = value * 10U + digit;
    }
    result = value;
    return true;
  }

 private:
  using Evaluate = int32_t (*)(lv_draw_unit_t*, lv_draw_task_t*);
  Evaluate original_ = nullptr;
  uint32_t threshold_ = 2048U;
  Statistics stats_;

  static Selector*& active() { static Selector* selector = nullptr; return selector; }

  static bool atMost(const lv_draw_task_t* task, uint32_t pixels) {
    if (!pixels) return false;
    const auto& a = task->area;
    const auto& c = task->clip_area;
    const int64_t x1 = a.x1 > c.x1 ? a.x1 : c.x1;
    const int64_t y1 = a.y1 > c.y1 ? a.y1 : c.y1;
    const int64_t x2 = a.x2 < c.x2 ? a.x2 : c.x2;
    const int64_t y2 = a.y2 < c.y2 ? a.y2 : c.y2;
    if (x2 < x1 || y2 < y1) return false;
    const uint64_t width = static_cast<uint64_t>(x2 - x1 + 1);
    const uint64_t height = static_cast<uint64_t>(y2 - y1 + 1);
    return width <= pixels / height;
  }

  static int32_t evaluate(lv_draw_unit_t* unit, lv_draw_task_t* task) {
    Selector& self = *active();
    const auto score = task->preference_score;
    const auto id = task->preferred_draw_unit_id;
    const int32_t accepted = self.original_(unit, task);
    if (!accepted || task->type != LV_DRAW_TASK_TYPE_FILL ||
        task->preferred_draw_unit_id != 80 || task->preference_score >= score) return accepted;

    ++self.stats_.fills;
    if (atMost(task, 512)) ++self.stats_.at_most_512;
    if (atMost(task, 2048)) ++self.stats_.at_most_2048;
    if (atMost(task, 8192)) ++self.stats_.at_most_8192;
    if (atMost(task, self.threshold_)) {
      // Restore only the evaluator's preference, before any cache/DMA work.
      // SW has either already nominated itself or will do so afterwards.
      task->preference_score = score;
      task->preferred_draw_unit_id = id;
      ++self.stats_.cpu;
      return 0;
    }
    ++self.stats_.ppa;
    return accepted;
  }
};

}  // namespace ofe_p4_fill_trial
