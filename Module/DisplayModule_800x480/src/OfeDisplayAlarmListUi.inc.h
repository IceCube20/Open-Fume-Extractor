// Eight reusable rows cover the viewport; the spacer keeps the full scroll range.
static uint8_t lv_update_alarm_center() {
  static bool updating = false;
  if (updating || !ui_alarm_list || !ui_alarm_spacer || !ui_alarm_rows[0]) return active_alarm_count;
  updating = true;
  const bool online = master_link_online();
  const uint8_t reported = !online ? 1 : (status.master_alarm_valid ? status.master_alarm_count : 0);
  const auto& pages = status.master_alarm_pages;
  const bool paged = online && pages.active && pages.total == reported &&
    pages.available >= status.master_alarm_item_count;
  const uint8_t available = !online ? 1 :
    (status.master_alarm_valid ? (paged ? pages.available : status.master_alarm_item_count) : 0);
  const uint8_t rows = reported ? available + (reported > available ? 1 : 0) : 1;
  const int height = int(rows) * 58 - 6;
  lv_obj_set_height(ui_alarm_spacer, height > 0 ? height : 1);
  int scroll = lv_obj_get_scroll_y(ui_alarm_list);
  const int max_scroll = height > lv_obj_get_height(ui_alarm_list) ? height - lv_obj_get_height(ui_alarm_list) : 0;
  if (scroll > max_scroll) { scroll = max_scroll; lv_obj_scroll_to_y(ui_alarm_list, scroll, LV_ANIM_OFF); }
  if (scroll < 0) scroll = 0;
  const uint8_t first = uint8_t(scroll / 58);
  uint8_t slot = 0;
  for (uint16_t index = first; index < rows && slot < 8; ++index) {
    lv_obj_set_y(ui_alarm_rows[slot], int(index) * 58);
    if (!online) {
      lv_alarm_add(slot, tr("MCU connection lost", "MCU-Verbindung verloren"),
        tr("No current bus data", "Keine aktuellen Busdaten"), true);
    } else if (!reported) {
      lv_alarm_add(slot, tr("No active alarms", "Keine aktiven Alarme"),
        tr("All connected systems are operating normally", "Alle verbundenen Systeme arbeiten normal"), false);
      lv_obj_set_style_bg_color(ui_alarm_rows[slot - 1], ui_theme_color(0x102B22, 0xE5F7EC), 0);
      lv_obj_set_style_border_color(ui_alarm_rows[slot - 1], lv_color_hex(0x2DFF88), 0);
      lv_obj_set_style_shadow_color(ui_alarm_rows[slot - 1], lv_color_hex(0x2DFF88), 0);
    } else if (index >= available) {
      lv_alarm_add(slot, tr("Alarms reported by MCU", "Alarme von der MCU gemeldet"),
        String("+") + String(reported - available) + tr(" - loading alarm details", " - Alarmdetails werden geladen"),
        status.master_alarm_critical_mask != 0);
    } else if (paged) {
      const auto& item = pages.items[index];
      lv_alarm_add(slot, master_alarm_title_text(item.addr, item.type, item.code),
        master_alarm_detail_text(item.code, item.value, item.type), (item.flags & 1U) != 0);
    } else {
      lv_alarm_add(slot, master_alarm_title_text(status.master_alarm_addr[index], status.master_alarm_type[index], status.master_alarm_code[index]),
        master_alarm_detail_text(status.master_alarm_code[index], status.master_alarm_value[index], status.master_alarm_type[index]),
        (status.master_alarm_critical_mask & (1U << index)) != 0);
    }
  }
  for (; slot < 8; ++slot) lv_set_visible(ui_alarm_rows[slot], false);
  active_alarm_count = reported;
  lv_update_alarm_header_ui();
  updating = false;
  return active_alarm_count;
}
static void lv_alarm_scroll_event(lv_event_t*) { lv_update_alarm_center(); }
