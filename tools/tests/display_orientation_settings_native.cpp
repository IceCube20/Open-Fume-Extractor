#include <cassert>
#include <cstdint>
#include <cstring>
#include <deque>
#include <iostream>
#include <vector>

constexpr uint8_t CMD_SET_STATE = 4, STATUS_OK = 0, STATUS_BAD_LEN = 1;
constexpr uint32_t CAP_DISPLAY = 1;
struct Frame { uint8_t cmd = CMD_SET_STATE | 0x80, len = 8, payload[192]{}; };
struct ModuleRecord {
  bool online = true, display_backlight_supported = false, display_rotation_supported = false;
  uint32_t caps = CAP_DISPLAY;
  uint8_t display_brightness_pct = 85, display_language = 0, display_theme = 0;
  uint8_t display_screensaver_min = 0, display_backlight_mode = 0, display_backlight_timeout_min = 5;
  uint8_t display_rotation = 0;
};
struct Registry {
  ModuleRecord module;
  ModuleRecord* find(uint8_t addr) { return addr == 0x40 ? &module : nullptr; }
};
struct MasterScheduler {
  Registry registry_;
  bool module_fw_active_ = false;
  uint8_t module_fw_target_ = 0;
  unsigned telemetry_reads = 0;
  std::deque<Frame> responses;
  std::vector<std::vector<uint8_t>> sent;
  bool request(uint8_t addr, uint8_t command, const uint8_t* payload, uint8_t len, Frame& response, unsigned timeout) {
    assert(addr == 0x40 && command == CMD_SET_STATE && timeout == 100);
    sent.emplace_back(payload, payload + len);
    if (responses.empty()) return false;
    response = responses.front(); responses.pop_front(); return true;
  }
  bool readTelemetry(uint8_t addr) { assert(addr == 0x40); ++telemetry_reads; return true; }
  bool setDisplaySettings(uint8_t addr, uint8_t brightness, uint8_t language, uint8_t theme,
                         uint8_t screensaver_min = 0xFF, uint8_t backlight_mode = 0xFF,
                         uint8_t backlight_timeout_min = 0xFF, uint8_t rotation = 0xFF);
};
#include "display_settings.inc.h"

static Frame response(uint8_t status, uint8_t len, uint8_t degrees = 180) {
  Frame frame;
  frame.len = len;
  frame.payload[0] = status;
  frame.payload[1] = 85; frame.payload[2] = 0; frame.payload[3] = 0;
  frame.payload[4] = 0; frame.payload[5] = 2; frame.payload[6] = 60; frame.payload[7] = degrees;
  return frame;
}
static bool rotate(MasterScheduler& scheduler, uint8_t degrees) {
  return scheduler.setDisplaySettings(0x40, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, degrees);
}
int main() {
  MasterScheduler legacy;
  assert(!rotate(legacy, 180) && legacy.sent.empty());
  legacy.responses = {response(STATUS_BAD_LEN, 1), response(STATUS_OK, 3)};
  assert(legacy.setDisplaySettings(0x40, 85, 0, 0));
  assert(legacy.sent.size() == 2 && legacy.sent[0].size() == 4 && legacy.sent[1].size() == 3);
  MasterScheduler explicit_saver;
  explicit_saver.responses = {response(STATUS_BAD_LEN, 1)};
  assert(!explicit_saver.setDisplaySettings(0x40, 85, 0, 0, 5) && explicit_saver.sent.size() == 1);
  for (uint8_t degrees : {uint8_t(0), uint8_t(180)}) {
    MasterScheduler current;
    current.registry_.module.display_rotation_supported = true;
    current.responses = {response(STATUS_OK, 8, degrees)};
    assert(rotate(current, degrees));
    assert(current.sent.size() == 1 && current.sent[0].size() == 7);
    assert(current.sent[0] == std::vector<uint8_t>({255,255,255,255,255,255,degrees}));
    assert(current.registry_.module.display_rotation == degrees && current.telemetry_reads == 1);
  }
  for (Frame bad : {response(STATUS_OK, 7), response(STATUS_OK, 8, 0), response(STATUS_BAD_LEN, 1)}) {
    MasterScheduler current;
    current.registry_.module.display_rotation_supported = true;
    current.responses = {bad};
    assert(!rotate(current, 180));
    assert(current.sent.size() == 1 && current.registry_.module.display_rotation == 0 && current.telemetry_reads == 0);
  }
  MasterScheduler invalid;
  invalid.registry_.module.display_rotation_supported = true;
  for (uint8_t degrees : {uint8_t(1), uint8_t(2), uint8_t(90), uint8_t(179)}) assert(!rotate(invalid, degrees));
  assert(invalid.sent.empty());
  invalid.registry_.module.online = false;
  assert(!rotate(invalid, 180) && invalid.sent.empty());
  invalid.registry_.module.online = true;
  invalid.module_fw_active_ = true; invalid.module_fw_target_ = 0x40;
  assert(!rotate(invalid, 180) && invalid.sent.empty());
  MasterScheduler backlight;
  backlight.registry_.module.display_backlight_supported = true;
  backlight.responses = {response(STATUS_OK, 7)};
  assert(backlight.setDisplaySettings(0x40, 255, 255, 255, 255, 2, 60));
  assert(backlight.sent[0].size() == 6);
  assert(backlight.registry_.module.display_backlight_mode == 2 && backlight.registry_.module.display_backlight_timeout_min == 60);
  std::cout << "PASS: actual MCU settings method, 0/180, echo validation, legacy fallback, offline/update guards\n";
}
