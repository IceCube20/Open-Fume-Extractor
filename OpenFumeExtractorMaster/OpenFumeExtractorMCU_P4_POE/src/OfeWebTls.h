#pragma once
#include "WebTlsConfig.h"
#if OFE_WEB_HTTPS_ENABLE
#include <Arduino.h>
#include <IPAddress.h>
#include <atomic>
class OfeWebTlsProxy;

class OfeWebTls {
public:
  using CurrentIp = IPAddress (*)();
  bool begin(uint64_t uid, const char* hostname, CurrentIp current, const IPAddress* extra, size_t count);
  const char* status() const;
  const char* certificate() const;
  const char* fingerprint() const;
  struct Metrics { uint32_t requests, connections, errors, uploaded, downloaded; };
  Metrics metrics() const;
  TaskHandle_t taskHandle() const { return state_.load() == Ready ? server_task_.load() : nullptr; }
  static bool eraseIdentity();
  static bool configureMemory();
private:
  enum State { Waiting, Initializing, Ready, IdentityError, MemoryError, SocketError };
  std::atomic<State> state_{Waiting};
  uint64_t uid_ = 0;
  char hostname_[64] = {}, fingerprint_[65] = {};
  CurrentIp current_ = nullptr;
  IPAddress extra_[3];
  size_t extra_count_ = 0;
  struct Identity;
  Identity* identity_ = nullptr;
  OfeWebTlsProxy* proxy_ = nullptr;
  std::atomic<TaskHandle_t> server_task_{nullptr};
  std::atomic<uint32_t> connections_{0};
  static void task(void* context);
  void run();
  bool prepareIdentity(IPAddress current);
  bool generateIdentity(IPAddress current);
};
#endif
