#pragma once
#include <atomic>
#include <cstring>

// CLI writes, GUI reads; this diagnostic switch is deliberately not saved to NVS.
class OfeDisplayPerfLog {
 public:
  enum class Result { NotCommand, Status, Invalid };
  bool enabled() const { return enabled_.load(std::memory_order_relaxed); }
  Result command(const char* text) {
    if (!text || std::strncmp(text, "perf auto", 9)) return Result::NotCommand;
    const char* arg = text + 9;
    if (*arg && *arg != ' ' && *arg != '\t') return Result::NotCommand;
    while (*arg == ' ' || *arg == '\t') ++arg;
    if (!*arg || !std::strcmp(arg, "status")) return Result::Status;
    if (!std::strcmp(arg, "on")) enabled_.store(true, std::memory_order_relaxed);
    else if (!std::strcmp(arg, "off")) enabled_.store(false, std::memory_order_relaxed);
    else return Result::Invalid;
    return Result::Status;
  }
 private:
  std::atomic<bool> enabled_{false};
};
