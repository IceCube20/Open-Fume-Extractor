#include <cassert>
#include <cstdio>
#include <initializer_list>
#include "../../benchmarks/P4TileTrial.h"

int main() {
  using namespace ofe_p4_tiles;
  uint32_t lines = 99, bytes = 99;
  for (const char* invalid : {"", "59", "61", "81", "800", "80x", " 80", "80 "}) {
    assert(!parse(invalid, lines));
    assert(lines == 99);
  }
  assert(!parse(nullptr, lines));
  for (uint32_t n = 60; n <= 80; n += 4) {
    assert(selection(800, n, 128000, bytes));
    assert(bytes == n * 1600);
  }
  assert(parse("60", lines) && lines == 60);
  assert(parse("80", lines) && lines == 80);
  bytes = 123;
  assert(!selection(800, 80, 127999, bytes) && bytes == 123);
  assert(!selection(800, 61, 128000, bytes) && bytes == 123);
  assert(!selection(0, 60, UINT32_MAX, bytes));
  assert(!selection(UINT32_MAX, 80, UINT32_MAX, bytes));
  assert(!selection(801, 60, UINT32_MAX, bytes));
  assert(selection(800, 60, 96000, bytes) && bytes == 96000);
  assert(!selection(800, 64, 96000, bytes));
  assert(late_startup_reserve >= 16384 + 8192 + 6144);
  std::puts("PASS: tile sizes, SRAM bounds, exact capacity, alignment, overflow, strict parsing and late task reserve");
}
