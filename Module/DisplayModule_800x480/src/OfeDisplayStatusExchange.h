#pragma once
#include <atomic>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <esp_timer.h>

// Transport owns model; the GUI owns a complete read view. Only the bounded
// copy takes the mutex. LVGL, flash writes and network sends never run in a
// GUI-held critical section. A busy producer leaves the previous view intact.
template<class Status, class Summary, unsigned Capacity> class OfeDisplayStatusExchange {
 public:
  struct State {
    Status value;
    Status previous;
    Summary modules[Capacity];
    Summary learned[Capacity];
    uint8_t count = 0, learned_count = 0;
    bool uptime_valid = false;
    uint32_t uptime_s = 0;
    uint32_t deferred = 0;
  };
  static_assert(std::is_trivially_copyable<State>::value, "Status snapshots must own their values");
  bool begin(State* model, State* gui) {
    if (!model || !gui || model == gui) return false;
    if (!mutex_) mutex_ = xSemaphoreCreateMutex();
    if (!mutex_) return false;
    model_ = model;
    gui_ = gui;
    return true;
  }
  bool inTransport() const {
    return owner_.load(std::memory_order_acquire) == xTaskGetCurrentTaskHandle();
  }
  State& selected() { return *(inTransport() ? model_ : gui_); }
  bool deferFlags(uint32_t flags) {
    if (!inTransport()) return false;
    model_->deferred |= flags;
    return true;
  }
  uint32_t takeFlags() {
    const uint32_t flags = gui_->deferred;
    gui_->deferred = 0;
    return flags;
  }
  bool tryPull() {
    if (xSemaphoreTake(mutex_, 0) != pdTRUE) return false;
    const uint32_t next = revision_.load(std::memory_order_relaxed);
    if (next != gui_revision_) {
      const uint32_t pending = gui_->deferred;
      std::memcpy(gui_, model_, sizeof(State));
      gui_->deferred |= pending;
      model_->deferred = 0;
      gui_revision_ = next;
    }
    xSemaphoreGive(mutex_);
    return true;
  }
  void requestSessionReset() { reset_requested_.store(true, std::memory_order_release); }
  void requestDismissUpdate() {
    if (inTransport()) return;
    dismiss_.store(0x10000U | (uint32_t(gui_->value.update_target) << 8) |
                   gui_->value.update_progress, std::memory_order_release);
  }
  class TransportGuard {
   public:
    explicit TransportGuard(OfeDisplayStatusExchange& owner, uint32_t* wait_us = nullptr) : owner_(owner) {
      const int64_t started = wait_us ? esp_timer_get_time() : 0;
      xSemaphoreTake(owner_.mutex_, portMAX_DELAY);
      if (wait_us) *wait_us = uint32_t(esp_timer_get_time() - started);
      owner_.owner_.store(xTaskGetCurrentTaskHandle(), std::memory_order_release);
      State& state = *owner_.model_;
      state.previous = state.value;
      if (owner_.reset_requested_.exchange(false, std::memory_order_acq_rel)) {
        state.learned_count = 0;
        std::memset(state.learned, 0, sizeof(state.learned));
        state.uptime_valid = false;
      }
      const uint32_t dismiss = owner_.dismiss_.exchange(0, std::memory_order_acq_rel);
      if (dismiss && state.value.update_target == uint8_t(dismiss >> 8) &&
          state.value.update_progress == uint8_t(dismiss)) {
        state.value.update_active = false;
        state.value.update_target = state.value.update_progress = 0;
        state.value.update_name[0] = 0;
      }
    }
    ~TransportGuard() {
      owner_.revision_.fetch_add(1, std::memory_order_release);
      owner_.owner_.store(nullptr, std::memory_order_release);
      xSemaphoreGive(owner_.mutex_);
    }
    TransportGuard(const TransportGuard&) = delete;
    TransportGuard& operator=(const TransportGuard&) = delete;
   private:
    OfeDisplayStatusExchange& owner_;
  };
 private:
  State* model_ = nullptr;
  State* gui_ = nullptr;
  SemaphoreHandle_t mutex_ = nullptr;
  std::atomic<TaskHandle_t> owner_{nullptr};
  std::atomic<uint32_t> revision_{0}, dismiss_{0};
  std::atomic<bool> reset_requested_{false};
  uint32_t gui_revision_ = 0;
};
