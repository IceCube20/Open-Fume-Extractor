#pragma once

#include <atomic>
#include <cstdint>
#include <cstring>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <esp_timer.h>

// Two caller-owned persistent records: transport model and GUI snapshot.
// GUI never waits for transport, and never holds the mutex while rendering.
template<class Detail> class OfeDisplayDetailExchange {
 public:
  bool begin(Detail* records) {
    if (!records) return false;
    if (!mutex_) mutex_ = xSemaphoreCreateMutex();
    if (!mutex_) return false;
    records_ = records;
    return true;
  }
  Detail* selected() {
    return records_ + (transport_owner_.load(std::memory_order_acquire) == xTaskGetCurrentTaskHandle() ? 0 : 1);
  }
  void request(uint8_t addr) {
    uint32_t old = requested_.load(std::memory_order_relaxed), next;
    do { next = ((old + 0x100U) & 0xFFFFFF00U) | addr; }
    while (!requested_.compare_exchange_weak(old, next, std::memory_order_release, std::memory_order_relaxed));
  }
  bool accepts(uint8_t addr) const {
    const uint8_t requested = uint8_t(requested_.load(std::memory_order_acquire));
    return !requested || requested == addr;
  }
  void requestIfChanged(uint8_t addr) {
    if (uint8_t(requested_.load(std::memory_order_acquire)) != addr) request(addr);
  }
  bool tryPull() {
    if (!mutex_ || revision_.load(std::memory_order_acquire) == gui_revision_) return false;
    if (xSemaphoreTake(mutex_, 0) != pdTRUE) return false;
    const uint32_t revision = revision_.load(std::memory_order_relaxed);
    const uint32_t requested = requested_.load(std::memory_order_acquire);
    bool changed = false;
    if (applied_ == requested && records_[0].valid &&
        records_[0].addr == uint8_t(requested) && records_[1].addr == uint8_t(requested)) {
      changed = std::memcmp(records_, records_ + 1, sizeof(Detail)) != 0;
      if (changed) std::memcpy(records_ + 1, records_, sizeof(Detail));
    }
    gui_revision_ = revision;
    xSemaphoreGive(mutex_);
    return changed;
  }

  class TransportGuard {
   public:
    TransportGuard(OfeDisplayDetailExchange& owner, bool publishes, uint32_t* wait_us = nullptr) : owner_(owner), publishes_(publishes) {
      const int64_t started = wait_us ? esp_timer_get_time() : 0;
      xSemaphoreTake(owner_.mutex_, portMAX_DELAY);
      if (wait_us) *wait_us = uint32_t(esp_timer_get_time() - started);
      owner_.transport_owner_.store(xTaskGetCurrentTaskHandle(), std::memory_order_release);
      const uint32_t requested = owner_.requested_.load(std::memory_order_acquire);
      if (owner_.applied_ != requested) {
        std::memset(owner_.records_, 0, sizeof(Detail));
        owner_.records_[0].addr = uint8_t(requested);
        owner_.applied_ = requested;
        publishes_ = true;
      }
    }
    ~TransportGuard() {
      if (publishes_) owner_.revision_.fetch_add(1, std::memory_order_release);
      owner_.transport_owner_.store(nullptr, std::memory_order_release);
      xSemaphoreGive(owner_.mutex_);
    }
    TransportGuard(const TransportGuard&) = delete;
    TransportGuard& operator=(const TransportGuard&) = delete;
   private:
    OfeDisplayDetailExchange& owner_;
    bool publishes_;
  };

 private:
  Detail* records_ = nullptr;
  SemaphoreHandle_t mutex_ = nullptr;
  std::atomic<TaskHandle_t> transport_owner_{nullptr};
  std::atomic<uint32_t> requested_{0}, revision_{0};
  uint32_t applied_ = 0, gui_revision_ = 0;
};
