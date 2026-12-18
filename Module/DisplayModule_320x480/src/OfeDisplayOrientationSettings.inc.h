#pragma once
static void load_display_rotation(uint8_t fallback) {
  Preferences rotation_prefs;
  uint8_t degrees = fallback;
  if (rotation_prefs.begin("display", true)) {
    degrees = rotation_prefs.getUChar("orient", fallback);
    rotation_prefs.end();
  }
  display_orientation.begin(OfeDisplayOrientation::valid(degrees) ? degrees : fallback);
}
static bool save_display_rotation(uint8_t degrees) {
  Preferences rotation_prefs;
  if (!rotation_prefs.begin("display", false)) return false;
  const bool ok = rotation_prefs.putUChar("orient", degrees) == sizeof(uint8_t) &&
                  rotation_prefs.getUChar("orient", 0xFF) == degrees;
  rotation_prefs.end();
#if defined(OFE_DISPLAY_ORIENTATION_RGB)
  display_resync_after_flash_write();
#endif
  return ok;
}
static bool request_display_rotation(uint8_t degrees) {
  return display_orientation.request(degrees, save_display_rotation);
}
static void lv_rotation_event(lv_event_t* event) {
  const uint8_t degrees = lv_dropdown_get_selected((lv_obj_t*)lv_event_get_target(event)) ? 180 : 0;
  if (!request_display_rotation(degrees)) {
    lv_dropdown_set_selected((lv_obj_t*)lv_event_get_target(event), display_orientation.selected() == 180 ? 1 : 0);
    debug_println("Display orientation unchanged: busy or settings write failed");
  }
}
