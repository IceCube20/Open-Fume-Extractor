#pragma once
#include <Arduino.h>
#include <lvgl.h>
#include "P4TimingRecorder.h"
#if LVGL_VERSION_MAJOR != 9 || LVGL_VERSION_MINOR != 6 || LVGL_VERSION_PATCH != 0 || LV_USE_OS != LV_OS_NONE
#error "P4 draw timing requires the reviewed synchronous LVGL 9.6.0 draw unit"
#endif
namespace ofe_p4_timing {
struct Clock { static uint32_t now() { return micros(); } };
using Timing = Recorder<Clock>;
Timing& recorder();
void begin(bool enabled);
bool onOwnerTask();
class Scope : public Timing::Scope {
 public:
  Scope(Timing& timing, Kind kind) : Timing::Scope(timing, kind, onOwnerTask()) {}
};
}
