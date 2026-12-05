#pragma once

#include <atomic>
#include <usb/usb_host.h>
#include <freertos/task.h>

// One owner task allocates/submits/releases a slot. Only its completion callback
// writes pending_. Keep the slot alive even after the caller's deadline expires.
class OfeUsbTransferSlot {
public:
  bool adopt(usb_transfer_t* transfer) {
    if (transfer_ || !transfer) return false;
    transfer_ = transfer;
    transfer_->context = this;
    return true;
  }
  usb_transfer_t* get() const { return transfer_; }
  bool pending() const { return pending_.load(std::memory_order_acquire); }
  void submitted() { pending_.store(true, std::memory_order_release); }
  void submissionFailed() { pending_.store(false, std::memory_order_release); }
  static void completed(usb_transfer_t* transfer) {
    // Last callback action: the owner may now read the result and free/reuse it.
    static_cast<OfeUsbTransferSlot*>(transfer->context)->pending_.store(false, std::memory_order_release);
  }
  bool wait(uint32_t timeout_ms) const {
    const TickType_t start = xTaskGetTickCount();
    const TickType_t budget = pdMS_TO_TICKS(timeout_ms);
    while (pending()) {
      if ((TickType_t)(xTaskGetTickCount() - start) >= budget) return false;
      vTaskDelay(1);
    }
    return true;
  }
  void cancelBulk() {
    if (!transfer_ || !pending() || cancel_attempted_ || !transfer_->bEndpointAddress) return;
    cancel_attempted_ = true;
    // IDF 5.5.5 usb_host.h: halt/flush apply to claimed-interface endpoints,
    // not EP0. Neither success nor failure substitutes for the callback barrier.
    usb_host_endpoint_halt(transfer_->device_handle, transfer_->bEndpointAddress);
    usb_host_endpoint_flush(transfer_->device_handle, transfer_->bEndpointAddress);
  }
  bool release() {
    if (pending()) return false;
    if (transfer_ && usb_host_transfer_free(transfer_) != ESP_OK) return false;
    transfer_ = nullptr;
    cancel_attempted_ = false;
    return true;
  }

private:
  usb_transfer_t* transfer_ = nullptr;
  std::atomic<bool> pending_{false};
  bool cancel_attempted_ = false;
};

// Created workers are parked before touching the SDK. A partial creation failure
// can therefore delete the parked peer without interrupting SDK processing.
class OfeUsbTaskPair {
public:
  bool prepare(TaskFunction_t library, TaskFunction_t client) {
    if (lib_ || client_) return false;
    lib_entry_ = library;
    client_entry_ = client;
    if (xTaskCreatePinnedToCore(libEntry, "jbcUsbLib", 4096, this, 3, &lib_, 0) != pdPASS) {
      lib_ = nullptr;
      return false;
    }
    if (xTaskCreatePinnedToCore(clientEntry, "jbcUsbClient", 4096, this, 4, &client_, 0) != pdPASS) {
      client_ = nullptr;
      discard();
      return false;
    }
    return true;
  }
  void run() { xTaskNotifyGive(lib_); xTaskNotifyGive(client_); }
  void discard() {
    if (lib_) vTaskDelete(lib_);
    if (client_) vTaskDelete(client_);
    lib_ = client_ = nullptr;
  }

private:
  static void libEntry(void* arg) {
    OfeUsbTaskPair* self = static_cast<OfeUsbTaskPair*>(arg);
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    self->lib_entry_(nullptr);
    vTaskDelete(nullptr);
  }
  static void clientEntry(void* arg) {
    OfeUsbTaskPair* self = static_cast<OfeUsbTaskPair*>(arg);
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    self->client_entry_(nullptr);
    vTaskDelete(nullptr);
  }
  TaskHandle_t lib_ = nullptr;
  TaskHandle_t client_ = nullptr;
  TaskFunction_t lib_entry_ = nullptr;
  TaskFunction_t client_entry_ = nullptr;
};
