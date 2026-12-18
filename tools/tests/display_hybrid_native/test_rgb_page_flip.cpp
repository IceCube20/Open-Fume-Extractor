#include <cassert>
#include <cstdio>
#include <cstdint>
#include <vector>
#include <algorithm>
#define DISPLAY_RGB_WIDTH 8
#define DISPLAY_RGB_HEIGHT 6
#define DRAM_ATTR
#define IRAM_ATTR
#ifdef OFE_RGB_PRODUCTION_TEST
#include OFE_RGB_SYNC_HEADER
using RgbTrialPageFlip = OfeRgbFrameSync;
template <int W, int H> using RgbTrialDirtyRows = OfeRgbDirtyRows<W, H>;
#define rgb_trial_events ofe_rgb_events
#define rgb_trial_completed ofe_rgb_completed
#define rgb_trial_wake ofe_rgb_wake
#else
#include "../../benchmarks/RgbTrialPageFlip.h"
#endif

FakeSerial Serial;
static uint32_t ticks = 0;
static esp_lcd_rgb_panel_frame_buf_complete_cb_t complete_cb = nullptr;
static uint16_t* submitted = nullptr;
static bool submit_fails = false, callback_enabled = true, event_during_submit = false;
static unsigned present_delay = 1;
bool allocation_fails = false;
unsigned allocations = 0, frees = 0;
static uint16_t* displayed = nullptr;
static std::vector<uint16_t> displayed_snapshot;
static bool event_during_bookkeeping = false, bookkeeping_event_armed = false;
static unsigned polling_calls = 0, semaphore_takes = 0;
static bool semaphore_creation_fails = false;

uint32_t micros() {
  if (bookkeeping_event_armed) {
    bookkeeping_event_armed = false;
    complete_cb(nullptr, nullptr, nullptr);
  }
  return ticks * 1000;
}
uint32_t xTaskGetTickCount() { return ticks; }
static void advance_tick() {
  if (displayed) assert(std::equal(displayed_snapshot.begin(), displayed_snapshot.end(), displayed));
  ++ticks;
  if (callback_enabled && ticks % present_delay == 0) complete_cb(nullptr, nullptr, nullptr);
}
void vTaskDelay(uint32_t n) {
  ++polling_calls;
  for (uint32_t i = 0; i < n; ++i) advance_tick();
}
#if defined(OFE_RGB_SCHEDULED_SYNC) && OFE_RGB_SCHEDULED_SYNC
SemaphoreHandle_t xSemaphoreCreateBinaryStatic(StaticSemaphore_t* buffer) {
  *buffer = {};
  return semaphore_creation_fails ? nullptr : buffer;
}
BaseType_t xSemaphoreGiveFromISR(SemaphoreHandle_t sem, BaseType_t* woken) {
  const bool was_full = sem->pending;
  sem->pending = true;
  *woken = sem->waiting ? pdTRUE : pdFALSE;
  return was_full ? pdFALSE : pdTRUE;
}
BaseType_t xSemaphoreTake(SemaphoreHandle_t sem, TickType_t timeout) {
  ++semaphore_takes;
  if (!sem->pending) {
    sem->waiting = true;
    for (TickType_t i = 0; i < timeout && !sem->pending; ++i) advance_tick();
    sem->waiting = false;
  }
  if (!sem->pending) return pdFALSE;
  sem->pending = false;
  return pdTRUE;
}
#endif
esp_err_t esp_lcd_rgb_panel_register_event_callbacks(
    esp_lcd_panel_handle_t, const esp_lcd_rgb_panel_event_callbacks_t* cb, void*) {
  complete_cb = cb->on_frame_buf_complete;
  return ESP_OK;
}
esp_err_t esp_lcd_panel_draw_bitmap(esp_lcd_panel_handle_t, int, int, int, int, const void* data) {
  if (submit_fails) return -1;
  submitted = (uint16_t*)data;
  if (event_during_submit) complete_cb(nullptr, nullptr, nullptr);
  if (event_during_bookkeeping) bookkeeping_event_armed = true;
  return ESP_OK;
}

int main() {
  uint16_t a[48] = {}, b[48] = {}, expected[48] = {};
  RgbTrialPageFlip sync;
  assert(sync.attach(nullptr));
  sync.begin(a);
  uint16_t* back = b;
  for (int frame = 1; frame <= 1000; ++frame) {
    assert(sync.acquire(back));
    if (frame == 500) rgb_trial_events.completed = UINT32_MAX - 1;
    displayed = back == a ? b : a;
    displayed_snapshot.assign(displayed, displayed + 48);
    const int x = frame % 8, y = frame % 6;
    back[y * 8 + x] = expected[y * 8 + x] = (uint16_t)frame;
    sync.damage(x, y, 1, 1);
    // An event before/inside submit must not release the old buffer.
    complete_cb(nullptr, nullptr, nullptr);
    event_during_submit = frame % 2;
    present_delay = (frame % 25) + 1;
    const auto before = rgb_trial_completed();
    uint16_t* finished = back;
    assert(sync.present(nullptr, back));
#if defined(OFE_RGB_PIPELINED_SYNC) && OFE_RGB_PIPELINED_SYNC
    assert(sync.queued() && back == finished);
    // Work on a separate SRAM tile must leave BOTH PSRAM images unchanged.
    const std::vector<uint16_t> queued_snapshot(finished, finished + 48);
    uint16_t tile[48];
    for (int i = 0; i < 48; ++i) tile[i] = uint16_t(frame + i);
    advance_tick();
    assert(tile[0] == uint16_t(frame));
    assert(std::equal(queued_snapshot.begin(), queued_snapshot.end(), finished));
    assert(sync.acquire(back));
    assert(!sync.queued());
#endif
    assert(rgb_trial_completed() - before >= (event_during_submit ? 2u : 1u));
    assert(submitted == finished && back != finished);
#if defined(OFE_RGB_DEFERRED_SYNC) && OFE_RGB_DEFERRED_SYNC
    assert(std::equal(finished, finished + 48, expected));
#else
    assert(std::equal(a, a + 48, expected));
    assert(std::equal(b, b + 48, expected));
#endif
  }
  // Direct GFX drawing must get a valid base before a transparent glyph/sparse
  // write followed by a full-damage flush, even immediately after a flip.
  displayed = back == a ? b : a;
  displayed_snapshot.assign(displayed, displayed + 48);
  sync.directDraw(back);
  assert(std::equal(back, back + 48, expected));
  back[17] = expected[17] = 12345;
  sync.damage(0, 0, 8, 6);
  assert(sync.present(nullptr, back));
  assert(sync.acquire(back));
  assert(std::equal(submitted, submitted + 48, expected));
  const unsigned allocated_before = allocations;
#ifndef OFE_RGB_PRODUCTION_TEST
  sync.resetStatistics();
#endif
  displayed = submitted;
  displayed_snapshot.assign(displayed, displayed + 48);
  assert(sync.present(nullptr, back)); // no fresh tiles: all stale pixels repaired
  assert(sync.acquire(back));
  assert(std::equal(submitted, submitted + 48, expected));
  assert(allocations == allocated_before); // no per-refresh allocations
#if defined(OFE_RGB_SCHEDULED_SYNC) && OFE_RGB_SCHEDULED_SYNC && !defined(OFE_RGB_PRODUCTION_TEST)
  // An IRQ while the task clears coverage metadata must already release the
  // buffer. Taking a fresh epoch afterwards would wait for an unnecessary frame.
  displayed = submitted;
  displayed_snapshot.assign(displayed, displayed + 48);
  event_during_bookkeeping = true;
  const unsigned takes_before = semaphore_takes;
  assert(sync.present(nullptr, back));
  assert(sync.acquire(back));
  assert(semaphore_takes == takes_before);
  event_during_bookkeeping = false;
  assert(polling_calls == 0);
  assert(std::equal(submitted, submitted + 48, expected));
#endif
#if defined(OFE_RGB_PIPELINED_SYNC) && OFE_RGB_PIPELINED_SYNC
  // Switching back to synchronous handoff must drain a queued frame, even when
  // the binary wake already contains a stale signal and the epoch has wrapped.
  displayed = submitted;
  displayed_snapshot.assign(displayed, displayed + 48);
  assert(sync.present(nullptr, back) && sync.queued());
  uint16_t* waiting = back;
  assert(sync.setPipelined(false, back));
  assert(back != waiting && !sync.queued() && !sync.pipelined());
  displayed = submitted;
  displayed_snapshot.assign(displayed, displayed + 48);
  assert(sync.present(nullptr, back) && !sync.queued());
  assert(sync.setPipelined(true, back));
  displayed = submitted;
  displayed_snapshot.assign(displayed, displayed + 48);
  assert(sync.present(nullptr, back) && sync.queued());
  // A diagnostic counter reset must not release a still-queued framebuffer.
#ifndef OFE_RGB_PRODUCTION_TEST
  sync.resetStatistics();
#endif
  waiting = back;
  sync.directDraw(back);
  assert(back != waiting && !sync.queued());
  assert(std::equal(back, back + 48, expected));
#endif
  displayed = nullptr;
  RgbTrialDirtyRows<8, 6> dirty;
  uint16_t src[48], dst[48] = {};
  std::fill(src, src + 48, uint16_t(7));
  dirty.add(-3, -2, 6, 4);
  dirty.add(6, 4, 99, 99);
  dirty.add(0, 0, 0, 1);
  assert(dirty.copy(dst, src) == 20);
  assert(dst[0] == 7 && dst[3] == 0 && dst[47] == 7);
  dirty.clear();
  assert(dirty.copy(dst, src) == 0);
  ticks = UINT32_MAX - 10;
  callback_enabled = false;
#if defined(OFE_RGB_PIPELINED_SYNC) && OFE_RGB_PIPELINED_SYNC
  assert(sync.present(nullptr, back));
  assert(!sync.acquire(back));
#else
  assert(!sync.present(nullptr, back));
#endif
  assert(back == nullptr);
  assert(!sync.present(nullptr, back));
  RgbTrialPageFlip failed;
  failed.attach(nullptr);
  failed.begin(a);
  back = b;
  submit_fails = true;
  assert(!failed.present(nullptr, back) && back == nullptr);
#if defined(OFE_RGB_DEFERRED_SYNC) && OFE_RGB_DEFERRED_SYNC
  allocation_fails = true;
  { RgbTrialPageFlip no_memory; assert(!no_memory.attach(nullptr)); }
#endif
#if defined(OFE_RGB_SCHEDULED_SYNC) && OFE_RGB_SCHEDULED_SYNC
  rgb_trial_wake = nullptr;
  semaphore_creation_fails = true;
  { RgbTrialPageFlip no_wake; assert(!no_wake.attach(nullptr)); }
  assert(polling_calls == 0);
#ifdef OFE_RGB_PRODUCTION_TEST
  std::puts("PASS: production IRQ wake, stale signals, no polling, static init failure and bounded timeout");
#else
  std::puts("PASS: IRQ semaphore wake, stale signals, IRQ during bookkeeping, no polling, static init failure and bounded timeout");
#endif
#endif
  std::puts("PASS: 1000 partial flips, old-event race, clipping, wrap-safe epochs and fail-closed paths");
#if defined(OFE_RGB_PIPELINED_SYNC) && OFE_RGB_PIPELINED_SYNC
  std::puts("PASS: queued framebuffer immutable during SRAM work, acquire before writes, drain/mode switch, direct GFX repair and deferred timeout");
#endif
}
