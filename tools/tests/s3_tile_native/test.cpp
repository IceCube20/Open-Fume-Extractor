#include <cassert>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include "OfeS3RenderExperiment.h"
#include "src/OfeDisplayMemory.h"

static size_t free_bytes, largest_block, allocated_bytes;
alignas(64) static uint8_t draw_storage[800 * 48 * 2];
size_t heap_caps_get_free_size(uint32_t caps) { assert(caps == 3); return free_bytes; }
size_t heap_caps_get_largest_free_block(uint32_t caps) { assert(caps == 3); return largest_block; }
void* heap_caps_aligned_alloc(size_t alignment, size_t bytes, uint32_t caps) {
  assert(alignment == 64 && caps == 3 && !allocated_bytes);
  if (bytes > free_bytes || bytes > largest_block) return nullptr;
  assert(bytes <= sizeof(draw_storage));
  allocated_bytes = bytes; free_bytes -= bytes;
  return draw_storage;
}
void heap_caps_free(void* memory) {
  assert(memory == draw_storage); free_bytes += allocated_bytes; allocated_bytes = 0;
}

class Preferences {
public:
  inline static std::map<std::string, uint8_t> values;
  inline static bool available = true, writable = true;
  bool begin(const char* name, bool) { assert(std::string(name) == "display"); return available; }
  uint8_t getUChar(const char* key, uint8_t fallback) {
    auto it = values.find(key); return it == values.end() ? fallback : it->second;
  }
  size_t putUChar(const char* key, uint8_t value) {
    if (!writable) return 0;
    values[key] = value; return 1;
  }
  void end() {}
};
struct SerialStub {
  void println(const char*) {}
  template<class... T> void printf(const char*, T...) {}
} Serial;
static const char render_nvs_key[] = "render_profile", tile_nvs_key[] = "render_tile";
static uint8_t render_mode = 0, tile_requested = 0;
static uint8_t* lvgl_draw_buf = nullptr;
static uint32_t lvgl_buf_pixels = 0, lvgl_buf_bytes = 0;
static bool lvgl_draw_buf_psram = false, lvgl_ready = true, fw_update_active = false;
static struct { uint32_t load() const { return 0; } } fw_update_reboot_ms;
static struct { bool update_active = false; } status;
static struct { bool active = false; } display_benchmark;
static struct { size_t reserve = 0; size_t drawBufferReserve() const { return reserve; } } display_wifi;
static bool render_native() { return ofe_s3_render::native(render_mode); }
static bool render_guarded() { return ofe_s3_render::guarded(render_mode); }
static struct Gfx { void requestDmaResync() {} } graphics, *gfx = &graphics;
static unsigned restarts = 0, deferred_restarts = 0;
static struct { void restart() { ++restarts; } } ESP;
static void debug_println(const char*) {}
template<class... T> static void debug_printf(const char*, T...) {}
static void backlight_off() {}
static void apply_backlight() {}
static void delay(unsigned) {}
static void serial_cli_print_render() {}
static bool render_sync_drain() { return true; }
static bool display_node_cli_defer_restart() { ++deferred_restarts; return true; }
#define DISPLAY_LVGL_FULL_REFRESH 0
#define LVGL_DRAW_BUFFER_LINES_FAST 40
#include "render-methods.inc.h"

static void memory(size_t reserve, unsigned available_lines, unsigned contiguous_lines = 48) {
  display_wifi.reserve = reserve;
  free_bytes = reserve + available_lines * 800U * 2U;
  largest_block = contiguous_lines * 800U * 2U;
  allocated_bytes = 0; lvgl_draw_buf = nullptr;
  lvgl_buf_pixels = lvgl_buf_bytes = 0; lvgl_draw_buf_psram = false;
}

int main() {
  // The actual remote/local CLI path persists 8 and schedules a deferred reset.
  serial_cli_render("8");
  assert(Preferences::values[render_nvs_key] == 8 && deferred_restarts == 1 && restarts == 0);
  Preferences::values[tile_nvs_key] = 40;
  render_load_at_boot();
  assert(render_mode == 8 && tile_requested == 40);
  assert(Preferences::values[render_nvs_key] == ofe_s3_render::trial(8));
  for (size_t reserve : {ofe_display_memory::RUNTIME_RESERVE, ofe_display_memory::STARTUP_RESERVE}) {
    for (unsigned available : {40U, 36U, 32U, 8U}) {
      memory(reserve, available);tile_requested = 40;
      reserve_lvgl_draw_buffer_early(800);
      assert(render_mode == 8 && lvgl_draw_buf && !lvgl_draw_buf_psram);
      assert(lvgl_buf_pixels == 800 * available && free_bytes >= reserve);
    }
    memory(reserve, 48, 32);tile_requested = 40;
    reserve_lvgl_draw_buffer_early(800);
    assert(lvgl_buf_pixels == 800 * 32 && free_bytes >= reserve); // fragmented SRAM
    memory(reserve, 48);tile_requested = 20;
    reserve_lvgl_draw_buffer_early(800);
    assert(lvgl_buf_pixels == 800 * 20); // never grow above the selected target
    memory(reserve, 48);tile_requested = 0;
    reserve_lvgl_draw_buffer_early(800);
    assert(lvgl_buf_pixels == 800 * 40); // existing automatic preference
    memory(reserve, 36);tile_requested = 0;
    reserve_lvgl_draw_buffer_early(800);
    assert(lvgl_buf_pixels == 800 * 36 && render_mode == 8); // tile reset workaround
  }
  assert(render_store(render_mode)); // equivalent to successful first-frame confirmation
  render_load_at_boot();assert(render_mode == 8); // selection survives the next boot
  memory(ofe_display_memory::RUNTIME_RESERVE, 0);tile_requested = 40;
  reserve_lvgl_draw_buffer_early(800);assert(!lvgl_draw_buf);
  render_load_at_boot();assert(render_mode == 0); // unconfirmed unsafe boot still falls back
  assert(Preferences::values[render_nvs_key] == 0);
  Preferences::writable = false;
  serial_cli_render("8");
  assert(deferred_restarts == 1 && Preferences::values[render_nvs_key] == 0);
  Preferences::writable = true;
  fw_update_active = true;serial_cli_render("8");
  assert(deferred_restarts == 1 && Preferences::values[render_nvs_key] == 0);
  std::puts("PASS: production CLI/NVS boot guard and adaptive hybrid SRAM tiles: B40/B36/B32/B8, fragmentation, target cap, both reserves, confirmation, OOM fallback and NVS/update refusal");
}
