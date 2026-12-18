#pragma once
#include <cstdint>
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>

// Fixed counters shared by the transport writer and read-only CLI snapshots.
class OfeDisplayTransportDiagnostics {
 public:
  enum Metric : uint8_t { StatusMutex, DetailMutex, BusPollGap, WifiRxGap, MetricCount };
  enum class WifiPhase : uint8_t {
    Unknown, Wired, Unconfigured, LinkDown, Resolving, Hello, Proof, Connected, WiredUpdate, WiredHoldoff
  };
  struct WifiState {
    WifiPhase phase = WifiPhase::Unknown;
    uint8_t mode = 0, update = 0;
    bool wifi = false, socket = false, retry = false, scanning = false, saving = false;
    uint32_t generation = 0;
  };
  struct Command {
    uint32_t at_ms = 0;
    uint8_t cmd = 0, seq = 0, src = 0, dst = 0;
    bool valid = false, network = false;
  };
  struct BusPeak {
    Command command;
    WifiState before, after;
    bool command_in_gap = false;
  };
  struct Sample {
    uint64_t total_us = 0;
    uint32_t count = 0, max_us = 0, max_at_ms = 0;
    uint32_t over_10ms = 0, over_50ms = 0, over_100ms = 0;
  };
  struct Snapshot {
    Sample samples[MetricCount];
    uint32_t reset_at_ms = 0, retry_deferrals = 0;
    BusPeak bus_peak;
  };
  void record(Metric metric, uint32_t us, uint32_t now_ms) {
    portENTER_CRITICAL(&mux_);
    add(metric, us, now_ms);
    portEXIT_CRITICAL(&mux_);
  }
  void noteCommand(uint8_t cmd, uint8_t seq, uint8_t src, uint8_t dst, bool network, uint32_t now_ms) {
    portENTER_CRITICAL(&mux_);
    last_command_ = {now_ms, cmd, seq, src, dst, true, network};
    command_since_poll_ = true;
    portEXIT_CRITICAL(&mux_);
  }
  void pollBus(uint32_t now_us, uint32_t now_ms, const WifiState& wifi) {
    portENTER_CRITICAL(&mux_);
    if (have_bus_) {
      const uint32_t gap = uint32_t(now_us - last_bus_us_);
      const Sample& sample = data_.samples[BusPollGap];
      if (sample.count != UINT32_MAX && (!sample.count || gap > sample.max_us))
        data_.bus_peak = {last_command_, last_wifi_, wifi, command_since_poll_};
      add(BusPollGap, gap, now_ms);
    }
    last_bus_us_ = now_us;
    last_wifi_ = wifi;
    command_since_poll_ = false;
    have_bus_ = true;
    portEXIT_CRITICAL(&mux_);
  }
  void pollBus(uint32_t now_us, uint32_t now_ms) { pollBus(now_us, now_ms, WifiState{}); }
  void pollWifi(uint32_t now_us, uint32_t now_ms) {
    portENTER_CRITICAL(&mux_);
    if (have_wifi_) add(WifiRxGap, uint32_t(now_us - last_wifi_us_), now_ms);
    last_wifi_us_ = now_us;
    have_wifi_ = true;
    portEXIT_CRITICAL(&mux_);
  }
  // Do not mistake disconnect/reconnect time for a connected receive pause.
  void breakWifiSeries() {
    portENTER_CRITICAL(&mux_);
    have_wifi_ = false;
    portEXIT_CRITICAL(&mux_);
  }
  void retryDeferred() {
    portENTER_CRITICAL(&mux_);
    if (data_.retry_deferrals != UINT32_MAX) ++data_.retry_deferrals;
    portEXIT_CRITICAL(&mux_);
  }
  Snapshot snapshot() {
    portENTER_CRITICAL(&mux_);
    const Snapshot result = data_;
    portEXIT_CRITICAL(&mux_);
    return result;
  }
  void reset(uint32_t now_ms) {
    portENTER_CRITICAL(&mux_);
    data_ = Snapshot{};
    data_.reset_at_ms = now_ms;
    have_bus_ = have_wifi_ = false;
    last_command_ = Command{};
    last_wifi_ = WifiState{};
    command_since_poll_ = false;
    portEXIT_CRITICAL(&mux_);
  }
 private:
  void add(Metric metric, uint32_t us, uint32_t now_ms) {
    Sample& s = data_.samples[metric];
    // Freeze a full counter rather than wrapping its average on a long run.
    if (s.count == UINT32_MAX) return;
    ++s.count;
    s.total_us += us;
    if (s.count == 1 || us > s.max_us) { s.max_us = us; s.max_at_ms = now_ms; }
    if (us > 10000U) ++s.over_10ms;
    if (us > 50000U) ++s.over_50ms;
    if (us > 100000U) ++s.over_100ms;
  }
  portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
  Snapshot data_;
  uint32_t last_bus_us_ = 0, last_wifi_us_ = 0;
  bool have_bus_ = false, have_wifi_ = false;
  Command last_command_;
  WifiState last_wifi_;
  bool command_since_poll_ = false;
};

inline OfeDisplayTransportDiagnostics& displayTransportDiagnostics() {
  static OfeDisplayTransportDiagnostics value;
  return value;
}
