#pragma once
#include "OfeP4PpaConfig.h"
#include <lvgl.h>
#include "OfeP4PpaPolicy.h"
#if OFE_P4_PPA
#include <lvgl_private.h>
#include <stdint.h>
#include <string.h>
#if LVGL_VERSION_MAJOR != 9 || LVGL_VERSION_MINOR != 6 || (LVGL_VERSION_PATCH != 0 && LVGL_VERSION_PATCH != 1)
#error "P4 fill selection requires reviewed LVGL 9.6.0 or 9.6.1"
#endif
#if LV_USE_OS != LV_OS_NONE || !LV_USE_DRAW_SW
#error "P4 fill selection requires synchronous PPA and software draw units"
#endif

// Installed before UI creation; all draw evaluation remains on the GUI task.
class OfeP4FillSelector {
 public:
  bool available() const { return original_ != nullptr; }
  const ofe_p4_ppa_policy::Policy& policy() const { return policy_; }
  bool setPolicy(const ofe_p4_ppa_policy::Policy& policy) {
    if (!available() || !ofe_p4_ppa_policy::supported(policy, OFE_P4_PPA_IMG)) return false;
    policy_ = policy;
    return true;
  }
  bool install() {
    if (original_) return true;
    lv_draw_unit_t* ppa = nullptr;
    bool software = false;
    for (lv_draw_unit_t* unit = LV_GLOBAL_DEFAULT()->draw_info.unit_head; unit; unit = unit->next) {
      if (unit->name && !strcmp(unit->name, "ESP_PPA")) {
        if (ppa) return false;
        ppa = unit;
      }
      if (unit->name && !strcmp(unit->name, "SW") && unit->evaluate_cb) software = true;
    }
    if (!ppa || !ppa->evaluate_cb || !software || active()) return false;
    original_ = ppa->evaluate_cb;
    active() = this;
    ppa->evaluate_cb = evaluate;
    return true;
  }
 private:
  using Evaluate = int32_t (*)(lv_draw_unit_t*, lv_draw_task_t*);
  Evaluate original_ = nullptr;
  ofe_p4_ppa_policy::Policy policy_ = ofe_p4_ppa_policy::defaults(OFE_P4_PPA_IMG);
  static OfeP4FillSelector*& active() { static OfeP4FillSelector* selector = nullptr; return selector; }
  static bool cpuFill(const lv_draw_task_t* task, uint32_t minimum) {
    const auto& a = task->area;
    const auto& c = task->clip_area;
    const int64_t x1 = a.x1 > c.x1 ? a.x1 : c.x1, y1 = a.y1 > c.y1 ? a.y1 : c.y1;
    const int64_t x2 = a.x2 < c.x2 ? a.x2 : c.x2, y2 = a.y2 < c.y2 ? a.y2 : c.y2;
    if (x2 < x1 || y2 < y1) return false;
    const uint64_t width = static_cast<uint64_t>(x2 - x1 + 1);
    const uint64_t height = static_cast<uint64_t>(y2 - y1 + 1);
    return width <= (static_cast<uint64_t>(minimum) - 1U) / height;
  }
  static int32_t evaluate(lv_draw_unit_t* unit, lv_draw_task_t* task) {
    const auto& policy = active()->policy_;
    if (policy.mode == ofe_p4_ppa_policy::Mode::Off ||
        (policy.mode == ofe_p4_ppa_policy::Mode::Fill && task->type != LV_DRAW_TASK_TYPE_FILL)) return 0;
    const auto score = task->preference_score, id = task->preferred_draw_unit_id;
    const int32_t accepted = active()->original_(unit, task);
    if (!accepted || task->type != LV_DRAW_TASK_TYPE_FILL || task->preferred_draw_unit_id != 80 ||
        task->preference_score >= score || !cpuFill(task, policy.minimum)) return accepted;
    // Undo only the PPA preference, before any cache maintenance or DMA work.
    task->preference_score = score;
    task->preferred_draw_unit_id = id;
    return 0;
  }
};
#else
class OfeP4FillSelector {
 public:
  bool install() { return true; }
  bool available() const { return false; }
  const ofe_p4_ppa_policy::Policy& policy() const { return policy_; }
  bool setPolicy(const ofe_p4_ppa_policy::Policy&) { return false; }
 private:
  ofe_p4_ppa_policy::Policy policy_{ofe_p4_ppa_policy::Mode::Off, ofe_p4_ppa_policy::referenceMinimum};
};
#endif
