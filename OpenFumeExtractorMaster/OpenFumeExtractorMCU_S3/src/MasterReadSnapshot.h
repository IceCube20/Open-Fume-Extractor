#pragma once
#include <atomic>
#include <new>

struct MasterReadModels {
  ModuleRegistry modules;
  ExtractorLogic control;
  MasterScheduler scheduling;
  explicit MasterReadModels(jbc_rs485::Link& link) : scheduling(link, modules, control) {}
};

// Web and MQTT each retain one PSRAM allocation. Nested helpers reuse the same
// generation; no task can take over a slot until its outer reader has finished.
struct MasterReadSlot {
  std::atomic<TaskHandle_t> owner{nullptr};
  std::atomic<TaskHandle_t> consumer{nullptr};
  std::atomic<bool> requested{false};
  MasterReadModels* models = nullptr;
  uint32_t captured_ms = 0;
  uint32_t command_generation = 0;
  bool valid = false;
  uint32_t captures = 0;
  unsigned depth = 0;
};
static MasterReadSlot master_read_slots[2];
static std::atomic<uint32_t> master_read_command_generation{1};
static bool master_read_is_main();

static MasterReadModels* master_read_models() {
  const TaskHandle_t task = xTaskGetCurrentTaskHandle();
  for (auto& slot : master_read_slots)
    if (slot.owner.load(std::memory_order_acquire) == task) return slot.models;
  return nullptr;
}
static const ModuleRegistry& master_read_registry() {
  auto* view = master_read_models();
  return view ? view->modules : registry;
}
static const ExtractorLogic& master_read_extractor() {
  auto* view = master_read_models();
  return view ? view->control : extractor;
}
static const MasterScheduler& master_read_scheduler() {
  auto* view = master_read_models();
  return view ? view->scheduling : scheduler;
}

class MasterReadScope {
 public:
  explicit MasterReadScope(bool enabled = true) {
    if (!enabled) { ready_ = true; return; }
    if (master_read_is_main()) { ready_ = true; return; }
    const TaskHandle_t task = xTaskGetCurrentTaskHandle();
    for (auto& slot : master_read_slots) {
      if (slot.owner.load(std::memory_order_acquire) != task) continue;
      slot_ = &slot;
      ++slot.depth;
      ready_ = true;
      return;
    }
    for (uint8_t i = 0; i < 2; ++i) {
      auto& slot = master_read_slots[i];
      TaskHandle_t consumer = nullptr;
      if (!slot.consumer.compare_exchange_strong(consumer, task, std::memory_order_acq_rel) && consumer != task) continue;
      const uint32_t started = millis();
      do {
        TaskHandle_t free = nullptr;
        if (slot.owner.compare_exchange_strong(free, task, std::memory_order_acq_rel)) {
          const bool stale = !slot.valid || uint32_t(millis() - slot.captured_ms) >= 50U ||
            slot.command_generation != master_read_command_generation.load(std::memory_order_acquire);
          if (stale) slot.requested.store(true, std::memory_order_release);
          if (slot.valid) {
            slot_ = &slot;
            slot.depth = 1;
            ready_ = true;
            return;
          }
          slot.owner.store(nullptr, std::memory_order_release);
        }
        if (uint32_t(millis() - started) >= 50U) return;
        vTaskDelay(1);
      } while (true);
    }
  }
  ~MasterReadScope() {
    if (slot_ && --slot_->depth == 0) slot_->owner.store(nullptr, std::memory_order_release);
  }
  explicit operator bool() const { return ready_; }
  MasterReadScope(const MasterReadScope&) = delete;
  MasterReadScope& operator=(const MasterReadScope&) = delete;
 private:
  MasterReadSlot* slot_ = nullptr;
  bool ready_ = false;
};

// Executed in the MCU loop, between complete scheduler/command operations.
static bool master_read_capture(uint8_t index) {
  if (index >= 2) return false;
  auto& slot = master_read_slots[index];
  if (!slot.models) {
    void* memory = heap_caps_malloc(sizeof(MasterReadModels), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!memory) return false;
    slot.models = new (memory) MasterReadModels(rs485_link);
  }
  if (!registry.copyReadSnapshotTo(slot.models->modules)) return false;
  slot.models->control = extractor;
  scheduler.copyReadSnapshotTo(slot.models->scheduling);
  slot.captured_ms = millis();
  slot.command_generation = master_read_command_generation.load(std::memory_order_acquire);
  slot.valid = true;
  ++slot.captures;
  return true;
}

static void master_read_service() {
  // Only the owner loop publishes, and only into a slot not currently read.
  // Readers never enqueue borrowed stack storage or wait through an OTA ACK.
  static int writer_tag;
  const TaskHandle_t writer = reinterpret_cast<TaskHandle_t>(&writer_tag);
  for (uint8_t index = 0; index < 2; ++index) {
    auto& slot = master_read_slots[index];
    if (!slot.requested.load(std::memory_order_acquire)) continue;
    TaskHandle_t free = nullptr;
    if (!slot.owner.compare_exchange_strong(free, writer, std::memory_order_acq_rel)) continue;
    if (slot.requested.exchange(false, std::memory_order_acq_rel)) master_read_capture(index);
    slot.owner.store(nullptr, std::memory_order_release);
  }
}
