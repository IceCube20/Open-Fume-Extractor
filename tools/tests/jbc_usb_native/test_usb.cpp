#include <algorithm>
#include <cassert>
#include <cstring>
#include <iostream>
#include <set>
#include <string>
#include <vector>
#include <usb/usb_host.h>
using std::max;

static TickType_t ticks;
static bool fw_update_active=false;
static TickType_t ota_on_tick;
static std::set<usb_transfer_t*> allocated, in_flight;
static std::vector<uint8_t> halted, flushed;
static int allocations, frees, closed, released, installed, registered, queues, streams, mutexes;
static int create_calls, fail_create, live_tasks, notifications, callbacks;
static int fail_free, fail_submit, fail_install, fail_register, fail_power, fail_resource;
static int fail_close, fail_release, fail_uninstall, fail_deregister, free_all_pending;
static int events_handled;
static bool auto_complete, short_read, cancel_completes, fail_cancel;
static usb_transfer_t* complete_on_tick;
static TickType_t completion_tick;
static TickType_t complete_after_submit;
static bool in_client_service;
static void complete(usb_transfer_t* t, usb_transfer_status_t status = USB_TRANSFER_STATUS_COMPLETED) {
  assert(in_flight.erase(t) == 1);
  t->status = status;
  t->actual_num_bytes = short_read ? USB_SETUP_PACKET_SIZE : t->num_bytes;
  ++callbacks;
  t->callback(t);
}
TickType_t xTaskGetTickCount() { return ticks; }
void vTaskDelay(TickType_t n) {
  ticks += n;
  if (ota_on_tick && ticks >= ota_on_tick) fw_update_active=true;
  if (complete_on_tick && (int32_t)(ticks - completion_tick) >= 0) {
    auto* t = complete_on_tick;
    complete_on_tick = nullptr;
    complete(t);
  }
}
BaseType_t xTaskCreatePinnedToCore(TaskFunction_t, const char*, uint32_t, void*, int, TaskHandle_t* h, int) {
  ++create_calls;
  if (fail_create == create_calls) return 0;
  ++live_tasks;
  *h = reinterpret_cast<void*>((uintptr_t)create_calls);
  return pdPASS;
}
void vTaskDelete(TaskHandle_t h) { assert(h); --live_tasks; }
void xTaskNotifyGive(TaskHandle_t h) { assert(h); ++notifications; }
uint32_t ulTaskNotifyTake(int, TickType_t) { assert(false); return 0; }

using QueueHandle_t = void*;
using StreamBufferHandle_t = void*;
using SemaphoreHandle_t = void*;
static bool mutex_locked;
static QueueHandle_t xQueueCreate(int, size_t) { if (fail_resource == 1) return nullptr; ++queues; return &queues; }
static StreamBufferHandle_t xStreamBufferCreate(size_t, size_t) { if (fail_resource == 2) return nullptr; ++streams; return &streams; }
static SemaphoreHandle_t xSemaphoreCreateMutex() { if (fail_resource == 3) return nullptr; ++mutexes; return &mutexes; }
static void vQueueDelete(QueueHandle_t) { --queues; }
static void vStreamBufferDelete(StreamBufferHandle_t) { --streams; }
static void vSemaphoreDelete(SemaphoreHandle_t) { --mutexes; }
static int xSemaphoreTake(SemaphoreHandle_t h, TickType_t wait) {
  assert(h && wait == 0);
  if (mutex_locked) return 0;
  mutex_locked = true;
  return pdTRUE;
}
static void xSemaphoreGive(SemaphoreHandle_t) { assert(mutex_locked); mutex_locked = false; }
static int xQueueReceive(QueueHandle_t, void*, TickType_t) { return 0; }
static void xQueueOverwrite(QueueHandle_t, const void*) {}
static void xStreamBufferReset(StreamBufferHandle_t) {}
static size_t xStreamBufferSend(StreamBufferHandle_t, const void*, size_t n, TickType_t) { return n; }
static uint32_t millis() { return ticks; }
static void delay(uint32_t n) { vTaskDelay(n); }

esp_err_t usb_host_transfer_alloc(size_t n, int, usb_transfer_t** t) {
  *t = new usb_transfer_t{};
  (*t)->data_buffer = new uint8_t[n]{};
  (*t)->data_buffer_size = n;
  allocated.insert(*t);
  ++allocations;
  return ESP_OK;
}
esp_err_t usb_host_transfer_free(usb_transfer_t* t) {
  assert(!in_flight.count(t));
  if (fail_free) { --fail_free; return ESP_FAIL; }
  assert(allocated.erase(t) == 1);
  delete[] t->data_buffer;
  delete t;
  ++frees;
  return ESP_OK;
}
esp_err_t usb_host_transfer_submit(usb_transfer_t* t) {
  if (fail_submit) { --fail_submit; return ESP_FAIL; }
  assert(allocated.count(t) && in_flight.insert(t).second);
  if (auto_complete && !(t->bEndpointAddress & 0x80)) complete(t);
  else if (complete_after_submit && !(t->bEndpointAddress & 0x80)) {
    complete_on_tick = t;
    completion_tick = ticks + complete_after_submit;
  }
  return ESP_OK;
}
esp_err_t usb_host_transfer_submit_control(usb_host_client_handle_t, usb_transfer_t* t) { return usb_host_transfer_submit(t); }
esp_err_t usb_host_endpoint_halt(usb_device_handle_t, uint8_t ep) { assert(ep && in_client_service); halted.push_back(ep); return fail_cancel ? ESP_FAIL : ESP_OK; }
esp_err_t usb_host_endpoint_flush(usb_device_handle_t, uint8_t ep) {
  assert(ep && in_client_service);
  flushed.push_back(ep);
  if (cancel_completes) {
    const auto pending = in_flight;
    for (auto* t : pending) if (t->bEndpointAddress == ep) complete(t, USB_TRANSFER_STATUS_CANCELED);
  }
  return fail_cancel ? ESP_FAIL : ESP_OK;
}
esp_err_t usb_host_interface_release(usb_host_client_handle_t, usb_device_handle_t, uint8_t) {
  assert(in_flight.empty() && in_client_service);
  if (fail_release) { --fail_release; return ESP_FAIL; }
  ++released; return ESP_OK;
}
esp_err_t usb_host_device_close(usb_host_client_handle_t, usb_device_handle_t) {
  assert(in_flight.empty() && in_client_service);
  if (fail_close) { --fail_close; return ESP_FAIL; }
  ++closed; return ESP_OK;
}
esp_err_t usb_host_device_open(usb_host_client_handle_t, uint8_t, usb_device_handle_t* dev) { *dev = &closed; return ESP_OK; }
esp_err_t usb_host_get_device_descriptor(usb_device_handle_t, const usb_device_desc_t** d) {
  static usb_device_desc_t desc{0x10c4, 0xea60}; *d = &desc; return ESP_OK;
}
esp_err_t usb_host_get_active_config_descriptor(usb_device_handle_t, const usb_config_desc_t**) { return ESP_FAIL; }
esp_err_t usb_host_interface_claim(usb_host_client_handle_t, usb_device_handle_t, uint8_t, uint8_t) { return ESP_OK; }
esp_err_t usb_host_lib_handle_events(TickType_t, uint32_t* flags) { ++events_handled; *flags = free_all_pending == 1 ? USB_HOST_LIB_EVENT_FLAGS_ALL_FREE : 0; return ESP_OK; }
esp_err_t usb_host_client_handle_events(usb_host_client_handle_t, TickType_t) { return ESP_OK; }
esp_err_t usb_host_client_deregister(usb_host_client_handle_t) { if (fail_deregister) return ESP_FAIL; --registered; return ESP_OK; }
esp_err_t usb_host_device_free_all() { return free_all_pending ? ESP_ERR_NOT_FINISHED : ESP_OK; }
esp_err_t usb_host_uninstall() { if (fail_uninstall) return ESP_FAIL; --installed; return ESP_OK; }
esp_err_t usb_host_install(const usb_host_config_t* cfg) { assert(cfg->root_port_unpowered); if (fail_install) return ESP_FAIL; ++installed; return ESP_OK; }
esp_err_t usb_host_client_register(const usb_host_client_config_t*, usb_host_client_handle_t* h) { if (fail_register) return ESP_FAIL; ++registered; *h = &registered; return ESP_OK; }
esp_err_t usb_host_lib_set_root_port_power(bool powered) { assert(powered && live_tasks == 2 && !notifications); return fail_power ? ESP_FAIL : ESP_OK; }

// Generated from the canonical sketch on every test run, not a reimplementation.
struct OfeRs485Task {
  struct IoPause {explicit IoPause(OfeRs485Task&) {}};
} rs485_worker;
#define __attribute__(attributes)
#include "generated_transport.inc.h"

static void device() {
  cp_dev = &closed;
  cp_ep_in = 0x81;
  cp_ep_out = 2;
  cp_interface_claimed = true;
  cp_transport_ready = true;
  usb_serial_backend = USB_SERIAL_BACKEND_CP210X;
}
static usb_transfer_t* rx() {
  assert(usb_host_transfer_alloc(64, 0, &cp_rx_transfer) == ESP_OK);
  auto* t = cp_rx_transfer;
  t->device_handle = cp_dev;
  t->bEndpointAddress = cp_ep_in;
  t->callback = cp_rx_cb;
  t->num_bytes = 64;
  assert(usb_rx_slot.adopt(t));
  usb_rx_slot.submitted();
  assert(usb_host_transfer_submit(t) == ESP_OK);
  usb_rx_enabled.store(true);
  return t;
}
static void done() { assert(in_flight.empty() && allocated.empty()); }
static void service() {
  in_client_service = true;
  service_usb_transfers();
  in_client_service = false;
}
static void finish_close() {
  for (int i = 0; i < 4; ++i) { close_cp210x(); service(); }
  close_cp210x();
}

int main(int argc, char** argv) {
  assert(argc == 2);
  const std::string test = argv[1];
  if (test.find("startup-") == 0) {
    if (test == "startup-first") fail_create = 1;
    if (test == "startup-second") fail_create = 2;
    if (test == "startup-install") fail_install = 1;
    if (test == "startup-register") fail_register = 1;
    if (test == "startup-power") fail_power = 1;
    if (test == "startup-queue") fail_resource = 1;
    if (test == "startup-stream") fail_resource = 2;
    if (test == "startup-mutex") fail_resource = 3;
    if (test == "startup-uninstall") { fail_create = 2; fail_uninstall = 1; }
    if (test == "startup-deregister") { fail_create = 2; fail_deregister = 1; }
    if (test == "startup-drain") { fail_create = 2; free_all_pending = 1; }
    if (test == "startup-drain-stuck") { fail_create = 2; free_all_pending = 2; }
    assert(!start_usb_host() && !usb_host_ready && !live_tasks && !notifications);
    const int calls = create_calls;
    assert(!start_usb_host() && create_calls == calls);
    assert(events_handled <= 20);
    if (!fail_uninstall && !fail_deregister && free_all_pending != 2) {
      assert(!installed && !registered && !queues && !streams && !mutexes);
    } else assert(usb_host_installed);
    done();
  } else {
    assert(start_usb_host() && usb_host_ready && live_tasks == 2 && notifications == 2);
    assert(start_usb_host() && create_calls == 2);
    device();
    uint8_t data[4] = {1, 2, 3, 4};
    if (test == "ota-active" || test == "ota-during-control" || test == "ota-during-bulk") {
      complete_after_submit=5;
      if (test=="ota-active") fw_update_active=true;
      else {
        ota_on_tick=2;
        if (test=="ota-during-control") assert(usb_control_out(3,0,data,sizeof(data)));
        else assert(cp210x_bulk_write(data,sizeof(data),7));
        assert(fw_update_active&&callbacks==1&&allocations==frees);
      }
      const int before=allocations;
      assert(!usb_control_out(3,0,data,sizeof(data)));
      assert(!usb_control_in(4,data,sizeof(data)));
      assert(!cp210x_bulk_write(data,sizeof(data)));
      assert(allocations==before&&in_flight.empty());
      ota_on_tick=0;fw_update_active=false;
      assert(usb_control_out(3,0,data,sizeof(data)));
      finish_close();
    } else if (test == "normal") {
      auto_complete = true;
      assert(usb_control_out(3, 0, data, sizeof(data)));
      assert(usb_control_in(4, data, sizeof(data)));
      assert(cp210x_bulk_write(data, sizeof(data)));
      assert(usb_tx_bytes == sizeof(data) && callbacks == 3);
      short_read = true;
      assert(!usb_control_in(4, data, sizeof(data)));
      finish_close();
    } else if (test == "async-normal") {
      complete_after_submit = 5;
      assert(usb_control_out(3, 0, data, sizeof(data)) && ticks == 5);
      assert(usb_control_in(4, data, sizeof(data)) && ticks == 10);
      assert(cp210x_bulk_write(data, sizeof(data), 7) && ticks == 15);
      assert(callbacks == 3 && allocations == frees);
      finish_close();
    } else if (test == "submission-fail") {
      fail_submit = 3;
      assert(!usb_control_out(3, 0, data, sizeof(data)));
      assert(!usb_control_in(4, data, sizeof(data)));
      assert(!cp210x_bulk_write(data, sizeof(data)));
      assert(callbacks == 0 && allocations == frees);
      finish_close();
    } else if (test == "control-late" || test == "control-in-late") {
      auto* r = rx();
      if (test == "control-late") assert(!usb_control_out(3, 0, data, sizeof(data)));
      else assert(!usb_control_in(4, data, sizeof(data)));
      auto* control = usb_ctrl_slot.get();
      assert(control && usb_ctrl_slot.pending() && ticks == 1200);
      const int count = allocations;
      for (int i = 0; i < 10000; ++i) {
        assert(!usb_control_out(3, 0, data, sizeof(data)));
        assert(!usb_control_in(4, data, sizeof(data)));
        assert(!cp210x_bulk_write(data, sizeof(data)));
        close_cp210x();
        service();
      }
      assert(allocations == count && !closed && !released && halted.size() == 1);
      complete(r, USB_TRANSFER_STATUS_CANCELED);
      close_cp210x();
      assert(cp_dev && !closed && usb_ctrl_slot.pending());
      complete(control);
      finish_close();
      assert(!cp_dev && closed == 1 && usb_disconnect_count == 1);
      device();
      // The old callback must not satisfy the next request's completion.
      assert(!usb_control_out(3, 0, data, sizeof(data)) && ticks == 2400);
      complete(usb_ctrl_slot.get());
      finish_close();
    } else if (test == "bulk-late" || test == "cancel-fail") {
      fail_cancel = test == "cancel-fail";
      assert(!cp210x_bulk_write(data, sizeof(data), 7));
      auto* t = usb_tx_slot.get();
      assert(t && ticks == 7 && !usb_tx_bytes);
      close_cp210x(false);
      service();
      assert(!closed && !released && halted.size() == 1 && flushed.size() == 1);
      complete(t, USB_TRANSFER_STATUS_CANCELED);
      finish_close();
      assert(!cp_dev && !usb_disconnect_count);
    } else if (test == "cancel-completes") {
      rx();
      cancel_completes = true;
      finish_close();
      assert(!cp_dev && closed == 1 && callbacks == 1);
    } else if (test == "rx-close") {
      auto* t = rx();
      mutex_locked = true;
      close_cp210x();
      assert(cp_dev && halted.empty() && !usb_rx_enabled.load());
      mutex_locked = false;
      close_cp210x();
      service();
      assert(cp_dev && !closed && usb_rx_slot.pending());
      complete(t, USB_TRANSFER_STATUS_NO_DEVICE);
      finish_close();
      assert(!cp_dev && !cp_rx_transfer);
    } else if (test == "rx-resubmit") {
      auto* t = rx();
      complete(t);
      assert(!usb_rx_slot.pending());
      service();
      assert(usb_rx_slot.pending() && allocations == 1);
      complete(t);
      fail_submit = 1;
      service();
      assert(!usb_rx_enabled.load() && cp_device_gone && !usb_rx_slot.pending());
      finish_close();
    } else if (test == "rx-close-race") {
      auto* t = rx();
      complete(t);
      close_cp210x();
      service();
      assert(!cp_rx_transfer && !usb_rx_enabled.load() && in_flight.empty());
      finish_close();
    } else if (test == "poll-drain") {
      rx();
      cp_device_gone = true;
      cancel_completes = true;
      poll_usb_transport();
      service();
      poll_usb_transport();
      assert(cp_dev && usb_close_phase == 2);
      service();
      poll_usb_transport();
      assert(!cp_dev && closed == 1);
    } else if (test == "free-fail") {
      auto_complete = true;
      fail_free = 1;
      assert(usb_control_out(3, 0, data, sizeof(data)));
      assert(usb_ctrl_slot.get() && !usb_ctrl_slot.pending() && frees == 0);
      assert(cp_device_gone && usb_transfer_blocked && !cp_transport_ready);
      assert(!usb_control_out(3, 0, data, sizeof(data)) && allocations == 1);
      finish_close();
      assert(!cp_dev && frees == 1);
    } else if (test == "close-fail") {
      fail_release = fail_close = 1;
      close_cp210x(); service(); assert(cp_dev && usb_close_claimed);
      close_cp210x(); service(); assert(cp_dev && !usb_close_claimed);
      finish_close(); assert(!cp_dev && closed == 1 && released == 1);
    } else if (test == "wait-wrap") {
      ticks = UINT32_MAX - 2;
      assert(!cp210x_bulk_write(data, sizeof(data), 7) && ticks == 4);
      complete(usb_tx_slot.get()); finish_close();
    } else { assert(false); }
    done();
  }
  std::cout << "PASS " << test << '\n';
}
