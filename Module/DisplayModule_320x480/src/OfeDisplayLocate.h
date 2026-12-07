#pragma once

#include <lvgl.h>
#include <cstring>
#include "OfeDisplayEventMailbox.h"
#include "OfeModuleLocate.h"

// Transport/loop only publishes state; all LVGL access stays on the GUI task.
class OfeDisplayLocate {
public:
  void publish(bool active, uint32_t now) {
    if (active == published_ && (!active || uint32_t(now - last_publish_ms_) < 500)) return;
    published_ = active;
    last_publish_ms_ = now;
    events_.publish(active ? 1 : 2, 0);
  }

  bool active() const { return active_; } // GUI task only.

  void tick(uint32_t now, const char* text, const lv_font_t* font) {
    const auto event = events_.take();
    if (event.type == 1) { active_ = true; refreshed_ms_ = now; }
    else if (event.type == 2) active_ = false;
    if (active_ && uint32_t(now - refreshed_ms_) >= ofe_locate::LEASE_MS) active_ = false;
    if (!active_ && !badge_) return;
    if (active_ && !badge_ && !create(font)) return;
    if (active_ != visible_) {
      visible_ = active_;
      for (auto bar : bars_) {
        if (visible_) lv_obj_remove_flag(bar, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(bar, LV_OBJ_FLAG_HIDDEN);
      }
      if (visible_) lv_obj_remove_flag(badge_, LV_OBJ_FLAG_HIDDEN);
      else lv_obj_add_flag(badge_, LV_OBJ_FLAG_HIDDEN);
      if (visible_) lv_obj_remove_flag(panel_, LV_OBJ_FLAG_HIDDEN);
      else lv_obj_add_flag(panel_, LV_OBJ_FLAG_HIDDEN);
    }
    if (!active_) return;
    if (!lv_label_get_text(badge_) || strcmp(lv_label_get_text(badge_), text)) {
      lv_label_set_text(badge_, text);
      lv_obj_center(badge_);
    }
    const uint8_t phase = uint8_t((now % 600) / 300);
    if (phase != phase_) {
      phase_ = phase;
      for (auto bar : bars_) lv_obj_set_style_bg_color(bar, lv_color_hex(phase ? 0xFFFFFF : 0x0024FF), 0);
    }
  }

private:
  bool create(const lv_font_t* font) {
    const int32_t w = lv_display_get_horizontal_resolution(lv_display_get_default());
    const int32_t h = lv_display_get_vertical_resolution(lv_display_get_default());
    const int32_t pw = w < 360 ? w - 32 : 320, ph = 124;
    const int32_t x = (w - pw) / 2, y = (h - ph) / 2;
    panel_ = lv_obj_create(lv_layer_top());
    if (!panel_) return false;
    lv_obj_remove_style_all(panel_);
    lv_obj_remove_flag(panel_, lv_obj_flag_t(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
    lv_obj_add_flag(panel_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_color(panel_, lv_color_hex(0x17212C), 0);
    lv_obj_set_style_bg_opa(panel_, LV_OPA_COVER, 0);
    lv_obj_set_size(panel_, pw, ph);
    lv_obj_set_pos(panel_, x, y);
    for (unsigned i = 0; i < 4; ++i) {
      auto bar = bars_[i] = lv_obj_create(lv_layer_top());
      if (!bar) { destroy(); return false; }
      lv_obj_remove_style_all(bar);
      lv_obj_remove_flag(bar, lv_obj_flag_t(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
      lv_obj_add_flag(bar, LV_OBJ_FLAG_HIDDEN);
      lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
      lv_obj_set_size(bar, i < 2 ? pw : 4, i < 2 ? 4 : ph - 8);
      lv_obj_set_pos(bar, x + (i == 3 ? pw - 4 : 0), y + (i < 2 ? (i == 1 ? ph - 4 : 0) : 4));
    }
    badge_ = lv_label_create(panel_);
    if (!badge_) { destroy(); return false; }
    lv_obj_remove_flag(badge_, lv_obj_flag_t(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
    lv_obj_add_flag(badge_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_text_color(badge_, lv_color_white(), 0);
    lv_obj_set_style_text_font(badge_, font, 0);
    lv_obj_set_style_text_align(badge_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(badge_, pw - 32);
    lv_label_set_long_mode(badge_, LV_LABEL_LONG_WRAP);
    return true;
  }

  void destroy() {
    for (auto& bar : bars_) {
      if (bar) lv_obj_delete(bar);
      bar = nullptr;
    }
    if (panel_) lv_obj_delete(panel_);
    panel_ = nullptr;
    badge_ = nullptr;
  }

  OfeDisplayEventMailbox events_;
  bool published_ = false;
  uint32_t last_publish_ms_ = 0;
  bool active_ = false, visible_ = false;
  uint32_t refreshed_ms_ = 0;
  uint8_t phase_ = 0xFF;
  lv_obj_t* bars_[4] = {};
  lv_obj_t* badge_ = nullptr;
  lv_obj_t* panel_ = nullptr;
};
