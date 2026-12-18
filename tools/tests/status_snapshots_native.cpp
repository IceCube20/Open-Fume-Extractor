#include <atomic>
#include <cassert>
#include <chrono>
#include <cstring>
#include <future>
#include <iostream>
#include <mutex>
#include <thread>
#include <cstddef>
#include <cstdlib>
#include "OfeDisplayStatusExchange.h"

static bool fail_mutex = false;
static std::atomic<bool> fail_memory{false};
static std::atomic<uint32_t> clock_ms{100};
TaskHandle_t xTaskGetCurrentTaskHandle() { static thread_local int identity; return &identity; }
SemaphoreHandle_t xSemaphoreCreateMutex() { return fail_mutex ? nullptr : new std::mutex; }
int xSemaphoreTake(SemaphoreHandle_t p, uint32_t timeout) {
  auto& mutex = *static_cast<std::mutex*>(p);
  if (!timeout) return mutex.try_lock() ? pdTRUE : 0;
  mutex.lock(); return pdTRUE;
}
void xSemaphoreGive(SemaphoreHandle_t p) { static_cast<std::mutex*>(p)->unlock(); }
uint32_t millis() {
  static const auto epoch = std::chrono::steady_clock::now();
  return clock_ms.load() + uint32_t(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - epoch).count());
}
void vTaskDelay(uint32_t ticks) { std::this_thread::sleep_for(std::chrono::milliseconds(ticks)); }
constexpr int MALLOC_CAP_SPIRAM = 1, MALLOC_CAP_8BIT = 2;
void* heap_caps_malloc(size_t bytes, int caps) {
  assert(caps == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  return fail_memory ? nullptr : std::malloc(bytes);
}
struct Status {
  uint32_t generation = 0;
  bool update_active = false;
  uint8_t update_target = 0, update_progress = 0;
  char update_name[32]{};
};
struct Summary { uint32_t generation = 0; uint8_t bytes[128]{}; };
using Exchange = OfeDisplayStatusExchange<Status, Summary, 33>;

namespace jbc_rs485 { struct Link {}; }
struct ModuleRecord {
  uint64_t uid = 0;
  uint8_t addr = 0;
  bool universal_descriptor_valid = false;
  uint32_t universal_descriptor_crc = 0, universal_descriptor_last_ms = 0;
  char universal_descriptor[16384]{};
  uint32_t generation = 0;
};
struct ModuleRegistry {
  ModuleRecord records_[3];
  uint8_t count_ = 0;
  bool begin() { return !fail_memory; }
  bool beginReadSnapshot() { return !fail_memory; }
#include "registry_copy.inc.h"
};
struct ExtractorLogic { uint32_t generation = 0; };
struct MasterScheduler {
  jbc_rs485::Link& link;
  ModuleRegistry& registry;
  ExtractorLogic& extractor;
  uint32_t generation = 0;
  MasterScheduler(jbc_rs485::Link& l, ModuleRegistry& r, ExtractorLogic& e) : link(l), registry(r), extractor(e) {}
  void copyReadSnapshotTo(MasterScheduler& out) const { out.generation = generation; }
};
static ModuleRegistry registry;
static ExtractorLogic extractor;
static jbc_rs485::Link rs485_link;
static MasterScheduler scheduler(rs485_link, registry, extractor);
#include "MasterReadSnapshot.h"
static std::mutex owner_loop;
static thread_local bool is_main = false;
static bool master_read_is_main() { return is_main; }

static void display_test() {
  auto model = std::make_unique<Exchange::State>();
  auto gui = std::make_unique<Exchange::State>();
  Exchange exchange;
  assert(!exchange.begin(nullptr, gui.get()));
  assert(!exchange.begin(gui.get(), gui.get()));
  fail_mutex = true; assert(!exchange.begin(model.get(), gui.get())); fail_mutex = false;
  assert(exchange.begin(model.get(), gui.get()));
  std::atomic<bool> writing{false}, release{false};
  auto blocked = std::async(std::launch::async, [&] {
    Exchange::TransportGuard guard(exchange);
    assert(exchange.inTransport());
    exchange.selected().value.generation = 1;
    assert(exchange.deferFlags(8));
    writing = true;
    while (!release.load()) std::this_thread::yield();
    exchange.selected().count = 33;
  });
  while (!writing.load()) std::this_thread::yield();
  const auto start = std::chrono::steady_clock::now();
  for (int i = 0; i < 1000; ++i) assert(!exchange.tryPull());
  assert(std::chrono::steady_clock::now() - start < std::chrono::milliseconds(500));
  assert(exchange.selected().value.generation == 0 && exchange.takeFlags() == 0);
  release = true; blocked.get();
  assert(exchange.tryPull() && exchange.selected().count == 33);
  assert(exchange.takeFlags() == 8 && exchange.takeFlags() == 0);
  std::atomic<bool> finished{false};
  auto writer = std::async(std::launch::async, [&] {
    for (uint32_t generation = 2; generation < 5000; ++generation) {
      Exchange::TransportGuard guard(exchange);
      auto& state = exchange.selected();
      state.value.generation = generation;
      for (auto& summary : state.modules) {
        summary.generation = generation;
        std::memset(summary.bytes, uint8_t(generation), sizeof(summary.bytes));
      }
      exchange.deferFlags(16);
    }
    finished = true;
  });
  while (!finished.load()) if (exchange.tryPull() && exchange.selected().value.generation >= 2) {
    const auto& state = exchange.selected();
    for (const auto& summary : state.modules) {
      assert(summary.generation == state.value.generation);
      for (auto byte : summary.bytes) assert(byte == uint8_t(state.value.generation));
    }
  }
  writer.get(); assert(exchange.tryPull()); assert(exchange.takeFlags() == 16);
  { Exchange::TransportGuard guard(exchange);
    auto& state = exchange.selected();
    state.value.update_active = true; state.value.update_target = 0x41; state.value.update_progress = 100;
    state.learned_count = 1; state.uptime_valid = true;
  }
  assert(exchange.tryPull()); exchange.requestDismissUpdate(); exchange.requestSessionReset();
  { Exchange::TransportGuard guard(exchange);
    assert(!exchange.selected().value.update_active && exchange.selected().learned_count == 0);
    assert(!exchange.selected().uptime_valid);
  }
  assert(exchange.tryPull());
  // A stale dismissal cannot clear an update of another target.
  exchange.requestDismissUpdate();
  { Exchange::TransportGuard guard(exchange);
    exchange.selected().value.update_active = true;
    exchange.selected().value.update_target = 0x42;
  }
  { Exchange::TransportGuard guard(exchange); assert(exchange.selected().value.update_active); }
}

static void mcu_test() {
  registry.count_ = 2;
  registry.records_[0].uid = 123; registry.records_[0].addr = 0x50;
  registry.records_[0].universal_descriptor_valid = true;
  registry.records_[0].universal_descriptor_crc = 99;
  std::strcpy(registry.records_[0].universal_descriptor, "owned descriptor");
  ModuleRegistry copy;
  assert(registry.copyReadSnapshotTo(copy));
  registry.records_[0].generation = 7;
  assert(registry.copyReadSnapshotTo(copy));
  assert(copy.records_[0].generation == 7);
  // A changed identity with identical metadata still replaces the text.
  registry.records_[0].uid = 456;
  std::strcpy(registry.records_[0].universal_descriptor, "replacement");
  assert(registry.copyReadSnapshotTo(copy));
  assert(std::strcmp(copy.records_[0].universal_descriptor, "replacement") == 0);
  registry.records_[0].generation = 0;
  std::atomic<bool> done{false};
  std::atomic<unsigned> ready_readers{0};
  std::atomic<unsigned> completed_readers{0};
  auto writer = std::async(std::launch::async, [&] {
    for (uint32_t i = 1; i < 10000 || completed_readers.load() < 2; ++i) {
      std::lock_guard<std::mutex> owner(owner_loop);
      registry.records_[0].generation = extractor.generation = scheduler.generation = i;
      master_read_command_generation.fetch_add(1);
      master_read_service();
      if (i >= 9999) done = true;
    }
  });
  auto reader = [&] {
    {
      MasterReadScope initial;
      assert(initial);
      ++ready_readers;
      while (ready_readers.load() < 2) std::this_thread::yield();
    }
    unsigned reads = 0;
    do {
      MasterReadScope read;
      assert(read);
      const auto* snapshot = master_read_models();
      assert(snapshot && &snapshot->modules != &registry);
      const auto generation = master_read_registry().records_[0].generation;
      MasterReadScope nested;
      assert(nested && snapshot == master_read_models());
      assert(master_read_extractor().generation == generation);
      assert(master_read_scheduler().generation == generation);
      assert(&snapshot->scheduling.registry == &snapshot->modules);
      assert(&snapshot->scheduling.extractor == &snapshot->control);
      ++reads;
    } while (!done.load() || reads < 1000);
    ++completed_readers;
  };
  auto first = std::async(std::launch::async, reader);
  auto second = std::async(std::launch::async, reader);
  writer.get(); first.get(); second.get();
  assert(master_read_slots[0].captures && master_read_slots[1].captures);
  // Exhaustion fails closed, instead of exposing live models to a third reader.
  { MasterReadScope third; assert(!third); }
  is_main = true;
  { MasterReadScope direct; assert(direct && &master_read_registry() == &registry); }
  is_main = false;
  for (auto& slot : master_read_slots) {
    slot.consumer.store(nullptr); slot.valid = false;
  }
  auto* retained = master_read_slots[0].models;
  master_read_slots[0].models = nullptr;
  fail_memory = true;
  { MasterReadScope failure; assert(!failure); }
  master_read_service(); assert(!master_read_slots[0].models);
  fail_memory = false;
  master_read_slots[0].requested = true;
  master_read_service();
  { MasterReadScope retry; assert(retry); }
  const unsigned before = master_read_slots[0].captures;
  { MasterReadScope cached; assert(cached); }
  assert(master_read_slots[0].captures == before);
  master_read_command_generation.fetch_add(1);
  {
    const auto start = std::chrono::steady_clock::now();
    MasterReadScope previous_during_stalled_loop;
    assert(previous_during_stalled_loop);
    assert(std::chrono::steady_clock::now() - start < std::chrono::milliseconds(20));
    assert(master_read_slots[0].requested.load());
    const auto generation = master_read_registry().records_[0].generation;
    registry.records_[0].generation = extractor.generation = scheduler.generation = generation + 1;
    master_read_service(); // Active readers must not be overwritten.
    assert(master_read_slots[0].captures == before);
    assert(master_read_registry().records_[0].generation == generation);
  }
  master_read_service();
  assert(master_read_slots[0].captures == before + 1);
  { MasterReadScope fresh; assert(fresh); assert(master_read_registry().records_[0].generation == extractor.generation); }
  std::free(retained);
}
int main() {
  display_test(); mcu_test();
  std::cout << "PASS: coherent MCU/display generations, private descriptors, nested readers, OOM, slot exhaustion, busy GUI, deferred flags and reset/dismiss mailboxes\n";
}
