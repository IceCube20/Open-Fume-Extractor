#pragma once
#include <cstdint>

namespace ofe_p4_events {
struct Stats { uint32_t examined, skipped, forwarded; };
void bindGui();
bool enabled();
void select(bool value);
void reset();
void begin();
void end();
Stats stats();
}
