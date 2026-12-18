#include <cassert>
#include <cstdio>
#include <limits>
#include "../../benchmarks/P4TimingRecorder.h"

struct Clock {
  static uint32_t time, calls;
  static uint32_t now() { ++calls; return time; }
};
uint32_t Clock::time = 0;
uint32_t Clock::calls = 0;
using Timing = ofe_p4_timing::Recorder<Clock>;
using Kind = ofe_p4_timing::Kind;

static void nested(Timing& timing, unsigned count) {
  Timing::Scope scope(timing, Kind::Fill);
  ++Clock::time;
  if (count) nested(timing, count - 1);
  ++Clock::time;
}

int main() {
  Timing timing;
  for (int i = 0; i < 100; ++i) {
    Timing::Scope handler(timing, Kind::Handler);
    Timing::Scope label(timing, Kind::Label);
  }
  assert(Clock::calls == 0 && timing.sample(Kind::Handler).calls == 0);
  timing.begin(true);
  { Timing::Scope rejected_task(timing, Kind::Handler, false); }
  assert(Clock::calls == 0 && timing.sample(Kind::Handler).calls == 0);
  { Timing::Scope label(timing, Kind::Label); }
  assert(Clock::calls == 0 && timing.outsideCalls() == 1);
  Clock::time = 100;
  {
    Timing::Scope handler(timing, Kind::Handler);
    Clock::time = 105;
    { Timing::Scope fill(timing, Kind::Fill); Clock::time = 115; }
    Clock::time = 120;
    {
      Timing::Scope label(timing, Kind::Label);
      Clock::time = 130;
      { Timing::Scope image(timing, Kind::Image); Clock::time = 140; }
      Clock::time = 160;
    }
    Clock::time = 170;
    { Timing::Scope flush(timing, Kind::Flush); Clock::time = 190; }
    Clock::time = 200;
  }
  timing.stop();
  assert(timing.valid());
  assert(timing.sample(Kind::Handler).inclusive_us == 100);
  assert(timing.sample(Kind::Handler).exclusive_us == 30);
  assert(timing.sample(Kind::Label).inclusive_us == 40);
  assert(timing.sample(Kind::Label).exclusive_us == 30);
  uint64_t partition = 0;
  for (unsigned i = 0; i < static_cast<unsigned>(Kind::Count); ++i)
    partition += timing.sample(static_cast<Kind>(i)).exclusive_us;
  assert(partition == 100);  // Children are never counted twice.
  const uint32_t calls = Clock::calls;
  { Timing::Scope handler(timing, Kind::Handler); }
  assert(Clock::calls == calls);

  timing.begin(false);
  { Timing::Scope handler(timing, Kind::Handler); }
  assert(Clock::calls == calls && timing.sample(Kind::Handler).calls == 0);
  timing.begin(true);
  Clock::time = std::numeric_limits<uint32_t>::max() - 9U;
  { Timing::Scope handler(timing, Kind::Handler); Clock::time = 10; }
  assert(timing.sample(Kind::Handler).inclusive_us == 20);
  assert(timing.sample(Kind::Handler).max_us == 20);

  timing.begin(true);
  {
    Timing::Scope handler(timing, Kind::Handler);
    timing.clear();  // Simulate cancellation from a GUI callback.
  }
  assert(timing.valid() && timing.sample(Kind::Handler).calls == 0);
  timing.begin(true);
  {
    Timing::Scope handler(timing, Kind::Handler);
    nested(timing, Timing::max_depth + 2U);
  }
  assert(!timing.valid() && !timing.active());
  timing.begin(true);
  {
    Timing::Scope outer(timing, Kind::Handler);
    Timing::Scope recursive(timing, Kind::Handler);
  }
  assert(!timing.valid());
  timing.begin(true);
  {
    Timing::Scope handler(timing, Kind::Handler);
    timing.stop();
  }
  assert(!timing.valid());
  timing.begin(true);
  for (unsigned i = 0; i < 5000; ++i) {
    Timing::Scope handler(timing, Kind::Handler);
    Clock::time += 1000000;
  }
  timing.stop();
  assert(timing.valid());
  assert(timing.sample(Kind::Handler).inclusive_us == 5000000000ULL);
  assert(timing.sample(Kind::Handler).calls == 5000);
  std::puts("PASS: exclusive timing partition, zero idle clocks, cancellation, depth guard, rollover and 64-bit totals");
}
