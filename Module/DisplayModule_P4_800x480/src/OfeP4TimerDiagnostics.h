#pragma once
#include "OfeP4TimerDiagnosticsState.h"

#ifndef OFE_P4_TIMER_DIAGNOSTICS
#define OFE_P4_TIMER_DIAGNOSTICS 1
#endif

namespace ofe_p4_timer_diag {
int32_t begin(uint32_t firmware);
bool current(Snapshot& sample);
bool previous(Snapshot& sample);
void requestReset();
bool enabled();
int32_t startError();
} // namespace ofe_p4_timer_diag
