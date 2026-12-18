#include <cassert>
#include <cstdint>
#include <cstdio>

#define OFE_RGB_DIRECT_SWAP_NATIVE_TEST
#define IRAM_ATTR
using esp_err_t = int;
using BaseType_t = int;
using esp_lcd_panel_handle_t = void*;
constexpr int ESP_OK = 0, ESP_ERR_INVALID_STATE = 1, ESP_ERR_INVALID_ARG = 2;
constexpr int ESP_ERR_NO_MEM = 3, ESP_ERR_TIMEOUT = 4;
constexpr int pdTRUE = 1, pdFALSE = 0;
constexpr unsigned pdMS_TO_TICKS(unsigned ms) { return ms; }
struct StaticSemaphore_t { bool token = false; };
using SemaphoreHandle_t = StaticSemaphore_t*;
struct esp_lcd_rgb_panel_event_data_t {};
using Callback = bool (*)(esp_lcd_panel_handle_t, const esp_lcd_rgb_panel_event_data_t*, void*);
struct esp_lcd_rgb_panel_event_callbacks_t { Callback on_frame_buf_complete = nullptr; };
static Callback callback;
static void* context;
static int core = 1, lookup_error, register_error, draw_error, draws;
static bool acknowledge = true, boundary_during_submit = true;
static uint32_t clock_us;
static int panel, fb0, fb1, foreign;
static int xPortGetCoreID() { return core; }
static uint32_t micros() { return clock_us; }
static SemaphoreHandle_t xSemaphoreCreateBinaryStatic(StaticSemaphore_t* s) { s->token = false; return s; }
static int xSemaphoreGiveFromISR(SemaphoreHandle_t s, BaseType_t* woken) {
  s->token = true; *woken = pdTRUE; return pdTRUE;
}
static int xSemaphoreTake(SemaphoreHandle_t s, unsigned wait) {
  if (wait && acknowledge) { clock_us += 26000; callback(&panel, nullptr, context); }
  if (s->token) { s->token = false; return pdTRUE; }
  if (wait) clock_us += wait * 1000;
  return pdFALSE;
}
static esp_err_t esp_lcd_rgb_panel_get_frame_buffer(esp_lcd_panel_handle_t p, int n, void** a, void** b) {
  assert(p == &panel && n == 2); *a = &fb0; *b = &fb1; return lookup_error;
}
static esp_err_t esp_lcd_rgb_panel_register_event_callbacks(esp_lcd_panel_handle_t,
    const esp_lcd_rgb_panel_event_callbacks_t* cbs, void* arg) {
  if (!register_error) { callback = cbs->on_frame_buf_complete; context = arg; }
  return register_error;
}
static esp_err_t esp_lcd_panel_draw_bitmap(esp_lcd_panel_handle_t p, int x, int y, int w, int h, const void* data) {
  assert(p == &panel && !x && !y && w == 800 && h == 480);
  assert(data == &fb0 || data == &fb1); ++draws;
  // This event must not release LVGL: it might precede the driver's buffer selection.
  if (boundary_during_submit) assert(!callback(&panel, nullptr, context));
  return draw_error;
}
#include "../benchmarks/rgb_direct/OfeRgbDirectSwap.h"

int main() {
  OfeRgbDirectSwap wrong_core;
  core = 0; assert(wrong_core.begin(&panel, 800, 480) == ESP_ERR_INVALID_STATE); core = 1;
  OfeRgbDirectSwap missing;
  lookup_error = 33; assert(missing.begin(&panel, 800, 480) == 33); lookup_error = 0;
  register_error = 34; assert(missing.begin(&panel, 800, 480) == 34); register_error = 0;
  OfeRgbDirectSwap swap;
  assert(swap.begin(&panel, 800, 480) == ESP_OK);
  assert(swap.buffer(0) == &fb0 && swap.buffer(1) == &fb1 && !swap.buffer(2));
  assert(!callback(&panel, nullptr, context)); // Unsolicited old boundary is ignored.
  assert(swap.present(&foreign) == ESP_ERR_INVALID_ARG);
  assert(swap.present(&fb0) == ESP_ERR_INVALID_ARG); // Never render first into visible buffer 0.
  for (int i = 0; i < 100; ++i)
    assert(swap.present(i % 2 ? &fb0 : &fb1) == ESP_OK);
  assert(swap.swaps() == 100 && !swap.timeouts() && swap.maxWaitUs() == 26000);
  core = 0; assert(swap.present(&fb1) == ESP_ERR_INVALID_STATE); core = 1;
  acknowledge = false;
  assert(swap.present(&fb1) == ESP_ERR_TIMEOUT);
  assert(swap.timeouts() == 1 && swap.swaps() == 100);
  const int before = draws;
  acknowledge = true;
  assert(swap.present(&fb1) == ESP_ERR_INVALID_STATE && draws == before);
  OfeRgbDirectSwap error;
  assert(error.begin(&panel, 800, 480) == ESP_OK);
  draw_error = 35; assert(error.present(&fb1) == 35); draw_error = 0;
  assert(error.present(&fb1) == ESP_ERR_INVALID_STATE);
  std::puts("PASS: RGB DIRECT swap ownership, old ISR events, 100 alternating frames, wrong core, SDK errors, timeout latch");
}
