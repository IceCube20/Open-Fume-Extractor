#include <algorithm>
#include <atomic>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#include "OfeDisplayOrientation.h"

static OfeDisplayOrientation display_orientation;
static std::vector<std::string> events;
static bool lvgl_ready = true, fw_update_active = false;
static struct { bool update_active = false; } status;
static struct { bool active = false; } display_benchmark;
enum { LV_DISPLAY_RENDER_MODE_PARTIAL, LV_DISPLAY_RENDER_MODE_DIRECT, LV_DISPLAY_RENDER_MODE_FULL };
struct Display { int mode = LV_DISPLAY_RENDER_MODE_DIRECT; };
struct Input {};
static Display display;
static Display* lvgl_disp = &display;
static Input input;
static Input* lvgl_touch_indev = &input;
static bool full_invalid = false, transfers_pending = true, fail_drain = false;
static std::vector<uint16_t> image;
[[maybe_unused]] static bool render_native() { return true; }
[[maybe_unused]] static bool render_direct() { return display_orientation.active() == 0; }
static uint8_t render_rotation() { return display_orientation.active() == 180 ? 2 : 0; }
[[maybe_unused]] static bool render_sync_drain() {
  events.push_back("drain");
  if (fail_drain) return false;
  transfers_pending = false;
  return true;
}
[[maybe_unused]] static void native_render_fail(const char* message) { throw std::runtime_error(message); }
struct Graphics {
  void setRotation(uint8_t rotation) {
    assert(!transfers_pending && rotation == render_rotation());
    events.push_back("rotation");
  }
};
static Graphics graphics;
static Graphics* gfx = &graphics;
static void backlight_off() { events.push_back("dark"); }
[[maybe_unused]] static void lv_display_flush_ready(Display*) { assert(!transfers_pending); events.push_back("ready"); }
static void lv_indev_reset(Input*, void*) { assert(!transfers_pending); events.push_back("touch-reset"); }
static void lv_indev_wait_release(Input*) { events.push_back("touch-release"); }
[[maybe_unused]] static void lv_display_set_render_mode(Display* target, int mode) {
  assert(!transfers_pending);
  assert(mode == (display_orientation.active() ? LV_DISPLAY_RENDER_MODE_FULL : LV_DISPLAY_RENDER_MODE_DIRECT));
  target->mode = mode;
  events.push_back("mode");
}
static void* lv_screen_active() { return &display; }
static void lv_obj_invalidate(void*) { full_invalid = true; events.push_back("invalidate"); }
static void lv_refr_now(Display* target) {
  assert(full_invalid && !transfers_pending);
#if defined(OFE_DISPLAY_ORIENTATION_RGB)
  assert(target->mode == (display_orientation.active() ? LV_DISPLAY_RENDER_MODE_FULL : LV_DISPLAY_RENDER_MODE_DIRECT));
#else
  (void)target;
#endif
  image.resize(12);
  for (uint16_t i = 0; i < image.size(); ++i) image[i] = i;
  if (display_orientation.active() == 180) OfeDisplayOrientation::reverse(image.data(), image.size());
  full_invalid = false;
  transfers_pending = true;
  events.push_back("redraw");
}
static void lvgl_flush_canvas_if_dirty(bool force) {
  assert(force);
  events.push_back("canvas");
}
[[maybe_unused]] static void st7796_complete_flush(Display*) { transfers_pending = false; events.push_back("spi-drain"); }
[[maybe_unused]] static void qspi_collect_full_frame(bool wait) { assert(wait); transfers_pending = false; events.push_back("qspi-drain"); }
static void lv_update_display_settings_widgets(bool force) { assert(force && !display_orientation.pending()); events.push_back("widgets"); }
static void apply_backlight() { assert(!transfers_pending && !display_orientation.pending()); events.push_back("light"); }
#include "OfeDisplayOrientationRuntime.inc.h"

static int stored_orientation = -1;
static unsigned preference_writes = 0;
static bool preference_begin_fails = false, preference_write_fails = false;
struct Preferences {
  bool begin(const char* name, bool readonly) {
    assert(std::string(name) == "display");
    return !preference_begin_fails && (!readonly || stored_orientation >= 0);
  }
  uint8_t getUChar(const char* name, uint8_t fallback) {
    assert(std::string(name) == "orient");
    return stored_orientation < 0 ? fallback : uint8_t(stored_orientation);
  }
  size_t putUChar(const char* name, uint8_t degrees) {
    assert(std::string(name) == "orient");
    if (preference_write_fails) return 0;
    ++preference_writes; stored_orientation = degrees; return sizeof(uint8_t);
  }
  void end() {}
};
struct lv_obj_t { uint16_t selected = 0; };
struct lv_event_t { lv_obj_t* target; };
static void* lv_event_get_target(lv_event_t* event) { return event->target; }
static uint16_t lv_dropdown_get_selected(lv_obj_t* obj) { return obj->selected; }
static void lv_dropdown_set_selected(lv_obj_t* obj, uint16_t selected) { obj->selected = selected; }
static void debug_println(const char*) {}
[[maybe_unused]] static void display_resync_after_flash_write() { events.push_back("resync"); }
#include "OfeDisplayOrientationSettings.inc.h"

static void persistence_and_ui() {
  load_display_rotation(180);
  assert(display_orientation.active() == 180 && display_orientation.selected() == 180);
  stored_orientation = 90;
  load_display_rotation(180);
  assert(display_orientation.active() == 180);
  stored_orientation = 0;
  load_display_rotation(180);
  assert(display_orientation.active() == 0);
  preference_begin_fails = true;
  assert(!request_display_rotation(180) && !display_orientation.pending());
  preference_begin_fails = false; preference_write_fails = true;
  assert(!request_display_rotation(180) && !display_orientation.pending() && stored_orientation == 0);
  preference_write_fails = false;
  lv_obj_t dropdown;
  dropdown.selected = 1;
  lv_event_t event{&dropdown};
  lv_rotation_event(&event);
  assert(stored_orientation == 180 && display_orientation.selected() == 180 && display_orientation.active() == 0);
  const unsigned before = preference_writes;
  assert(request_display_rotation(180) && preference_writes == before);
  dropdown.selected = 0;
  lv_rotation_event(&event);
  assert(dropdown.selected == 1 && display_orientation.selected() == 180);
  load_display_rotation(0); // A later boot restores the successfully stored choice.
  assert(display_orientation.active() == 180 && !display_orientation.pending());
}

static unsigned writes = 0;
static bool allow_save = true;
static bool save(uint8_t degrees) { assert(OfeDisplayOrientation::valid(degrees)); ++writes; return allow_save; }

static void state_machine() {
  OfeDisplayOrientation value;
  value.begin(180);
  uint8_t target = 99;
  assert(!value.take(target) && target == 99);
  for (uint8_t degrees : std::initializer_list<uint8_t>{1, 2, 90, 179, 255}) assert(!value.request(degrees, save));
  assert(!value.request(0, nullptr));
  allow_save = false;
  assert(!value.request(0, save) && !value.pending());
  assert(value.active() == 180 && value.selected() == 180);
  allow_save = true;
  assert(value.request(0, save));
  assert(value.active() == 180 && value.selected() == 0 && value.pending());
  const unsigned before = writes;
  assert(value.request(0, save) && writes == before); // Lost ACK: same request is idempotent.
  assert(!value.request(180, save));
  assert(value.take(target) && target == 0);
  assert(!value.take(target) && value.request(0, save) && !value.request(180, save));
  value.activate(target);
  value.finish();
  assert(value.active() == 0 && !value.pending());
  assert(value.request(0, save) && writes == before);
  value.begin(90);
  assert(value.active() == 0 && value.selected() == 0);
}

static void pixels() {
  for (size_t count : {size_t(0), size_t(1), size_t(9), size_t(12), size_t(800 * 480)}) {
    std::vector<uint16_t> pixels(count + 2, 0xDEAD);
    for (size_t i = 0; i < count; ++i) pixels[i + 1] = uint16_t(i);
    const auto original = pixels;
    OfeDisplayOrientation::reverse(pixels.data() + 1, count);
    assert(pixels.front() == 0xDEAD && pixels.back() == 0xDEAD);
    for (size_t i = 0; i < count; ++i) assert(pixels[i + 1] == original[count - i]);
    OfeDisplayOrientation::reverse(pixels.data() + 1, count);
    assert(pixels == original);
  }
  OfeDisplayOrientation::reverse(nullptr, 12);
}

static void live_switch() {
  display_orientation.begin(0);
  for (uint8_t degrees : std::initializer_list<uint8_t>{180, 0, 180, 0}) {
    assert(display_orientation.request(degrees, save));
    events.clear();
    fw_update_active = true; apply_pending_display_rotation(); fw_update_active = false;
    status.update_active = true; apply_pending_display_rotation(); status.update_active = false;
    display_benchmark.active = true; apply_pending_display_rotation(); display_benchmark.active = false;
    lvgl_ready = false; apply_pending_display_rotation(); lvgl_ready = true;
    assert(events.empty() && display_orientation.pending());
    transfers_pending = true;
    apply_pending_display_rotation();
    assert(!display_orientation.pending() && display_orientation.active() == degrees);
    assert(events.front() == "dark" && events.back() == "light");
    const auto invalidate = std::find(events.begin(), events.end(), "invalidate");
    const auto redraw = std::find(events.begin(), events.end(), "redraw");
    assert(invalidate < redraw);
    assert(std::find(events.begin(), events.end(), "touch-release") < redraw);
    for (size_t i = 0; i < image.size(); ++i) assert(image[i] == (degrees ? image.size() - i - 1 : i));
    const size_t count = events.size();
    apply_pending_display_rotation();
    assert(events.size() == count);
  }
}

static void concurrent_saving() {
  static std::atomic<bool> entered{false}, release{false};
  auto slow_save = +[](uint8_t) {
    entered = true;
    while (!release.load()) std::this_thread::yield();
    return true;
  };
  OfeDisplayOrientation value;
  std::thread producer([&] { assert(value.request(180, slow_save)); });
  while (!entered.load()) std::this_thread::yield();
  uint8_t target = 0;
  assert(!value.take(target) && value.active() == 0 && value.selected() == 0);
  assert(!value.request(0, save));
  release = true;
  producer.join();
  assert(value.take(target) && target == 180);
  value.activate(target); value.finish();
  assert(value.active() == 180 && !value.pending());
}

int main() {
  state_machine(); pixels(); concurrent_saving(); persistence_and_ui(); live_switch();
  std::cout << "PASS: orientation state, idempotence, save failure/persistence, UI, pixels and live drain/redraw ordering\n";
}
