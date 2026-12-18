#include <cassert>
#include <atomic>
#include <string>
#include <algorithm>
#include <array>
#include "OfeDisplayWifiSignal.h"

static bool lvgl_ready = true, fw_update_active = false;
static struct { bool update_active = false; } status;
static struct { bool active = false; } display_benchmark;
static struct { bool value = false; bool pending() const { return value; } } display_orientation;
static std::atomic<bool> rgb_resync_pending{false};
static std::string calls;
static bool native = true, accepted = true;
static struct {
  bool requestDmaResync() { calls += "R"; return accepted; }
} driver;
static auto* gfx = &driver;
static void* lvgl_disp = nullptr;
static bool render_native() { return native; }
static bool render_sync_drain() { calls += "D"; return true; }
static void native_render_fail(const char*) { assert(false); }
static void backlight_off() { calls += "B"; }
static void apply_backlight() { calls += "A"; }
static void lv_display_flush_ready(void*) { calls += "F"; }
static void* lv_screen_active() { return nullptr; }
static void lv_obj_invalidate(void*) { calls += "I"; }
static void lv_refr_now(void*) { calls += "N"; }
static void lvgl_flush_canvas_if_dirty(bool force) { assert(force); calls += "C"; }
static void delay(int ms) { assert(ms == 40); calls += "W"; }
static void debug_println(const char*) { calls += "L"; }
#include "OfeP4RgbResync.inc.h"

enum : uint8_t { MODULE_FAN_IO = 2, MODULE_FAN_IO_PRO = 3,
                 MODULE_WELLER_ZERO_SMOG = 5, MODULE_UNIVERSAL_RS232 = 7, MODULE_MODBUS_RTU = 8 };
struct DisplayModuleSummary { uint8_t type, addr; };
#include "home_order.inc.h"

int main() {
  using namespace ofe_wifi_signal;
  assert(levelFor(-59) == 3 && levelFor(-60) == 3);
  assert(levelFor(-61) == 2 && levelFor(-75) == 2 && levelFor(-76) == 1);
  Indicator value;
  assert(value.level() == 0);
  assert(value.sample(true, -64) && value.level() == 2);
  assert(!value.sample(true, -61) && !value.sample(true, -60));
  assert(!value.sample(true, -58));
  assert(value.sample(true, -57) && value.level() == 3);
  assert(!value.sample(true, -63));
  assert(value.sample(true, -64) && value.level() == 2);
  assert(!value.sample(true, -78));
  assert(value.sample(true, -79) && value.level() == 1);
  assert(!value.sample(true, -73));
  assert(value.sample(true, -72) && value.level() == 2);
  assert(value.sample(true, -90) && value.level() == 1);
  assert(value.sample(true, -45) && value.level() == 3);
  assert(value.sample(false, -45) && value.level() == 0);
  assert(!value.sample(true, 0) && !value.sample(true, -128));
  assert(value.sample(true, -75) && value.level() == 2);

  const std::array<DisplayModuleSummary, 5> modules{{
    {MODULE_MODBUS_RTU, 0x60}, {MODULE_WELLER_ZERO_SMOG, 0x30},
    {MODULE_FAN_IO_PRO, 0x21}, {MODULE_UNIVERSAL_RS232, 0x50}, {MODULE_FAN_IO_PRO, 0x20}
  }};
  for (uint8_t output : std::array<uint8_t, 7>{{0, 0x20, 0x21, 0x30, 0x50, 0x60, 0xFE}}) {
    auto sorted = modules;
    std::stable_sort(sorted.begin(), sorted.end(), [output](const auto& a, const auto& b) {
      return before(a, b, output);
    });
    const bool present = std::any_of(modules.begin(), modules.end(), [output](const auto& m) {
      return m.addr == output;
    });
    assert(sorted[0].addr == (present ? output : 0x20));
    for (const auto& a : modules) {
      assert(!before(a, a, output));
      for (const auto& b : modules)
        if (before(a, b, output)) assert(!before(b, a, output));
    }
    // Nothing is removed; only the chosen output moves ahead of the others.
    for (const auto& m : modules)
      assert(std::count_if(sorted.begin(), sorted.end(), [&](const auto& item) {
        return item.addr == m.addr;
      }) == 1);
    std::array<uint8_t, 5> remaining{};
    size_t count = 0;
    for (const auto& m : sorted) if (m.addr != output) remaining[count++] = m.addr;
    const std::array<uint8_t, 5> normal{{0x20, 0x21, 0x30, 0x50, 0x60}};
    size_t i = 0;
    for (uint8_t addr : normal) if (addr != output) assert(remaining[i++] == addr);
    assert(i == count);
  }

  apply_pending_rgb_resync();
  assert(calls.empty());
  rgb_resync_pending = true;
  fw_update_active = true;
  apply_pending_rgb_resync();
  assert(calls.empty() && rgb_resync_pending);
  fw_update_active = false;
  status.update_active = true;
  apply_pending_rgb_resync();
  assert(calls.empty() && rgb_resync_pending);
  status.update_active = false;
  display_benchmark.active = true;
  apply_pending_rgb_resync();
  assert(calls.empty() && rgb_resync_pending);
  display_benchmark.active = false;
  display_orientation.value = true;
  apply_pending_rgb_resync();
  assert(calls.empty() && rgb_resync_pending);
  display_orientation.value = false;
  apply_pending_rgb_resync();
  assert(calls == "BDFINCDFRWAL");
  assert(!rgb_resync_pending);
  calls.clear();
  native = false;
  accepted = false;
  rgb_resync_pending = true;
  apply_pending_rgb_resync();
  assert(calls == "BDINCDRAL");
}
