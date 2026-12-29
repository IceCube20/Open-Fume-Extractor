#pragma once
#include "NodeCliHelp.h"
#include <atomic>
// Published with the existing once-per-second CPU measurement, not from LVGL.
static std::atomic<uint32_t> node_cli_telemetry{0};
