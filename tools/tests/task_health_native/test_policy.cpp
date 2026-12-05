#include "TaskHealthPolicy.h"
#include <cassert>
#include <cstring>
#include <cstdio>
using namespace ofe_task_health;
int main() {
  Names names; char out[NAME_BYTES];
  const char raw[4] = {'A', '\n', 'B', 'C'};
  names.add(1, 7, raw, sizeof(raw));
  assert(names.get(1, 7, out) && !strcmp(out, "A?BC"));
  assert(!names.get(1, 8, out) && !out[0]);
  names.add(1, 8, "replacement", 12);
  assert(!names.get(1, 7, out)); assert(names.get(1, 8, out));
  char longName[80]; memset(longName, 'X', sizeof(longName));
  names.add(2, 9, longName, sizeof(longName));
  assert(names.get(2, 9, out) && strlen(out) == NAME_BYTES - 1);
  for (size_t i = 0; i < CAPACITY + 20; ++i) names.add(100 + i, uint32_t(i), "worker", 7);
  assert(names.get(100 + CAPACITY + 19, CAPACITY + 19, out));
  Warnings warnings;
  warnings.begin(); assert(!warnings.observe(1, 1, 4000)); warnings.finish();
  warnings.begin(); assert(warnings.observe(1, 1, WARN_BYTES)); warnings.finish();
  warnings.begin(); assert(!warnings.observe(1, 1, WARN_BYTES));
  assert(!warnings.observe(1, 1, WARN_BYTES - 127)); assert(warnings.observe(1, 1, WARN_BYTES - 128)); warnings.finish();
  warnings.begin(); assert(warnings.observe(1, 1, CRITICAL_BYTES)); warnings.finish();
  warnings.begin(); assert(!warnings.observe(1, 1, CRITICAL_BYTES)); warnings.finish();
  warnings.begin(); warnings.finish();
  warnings.begin(); assert(warnings.observe(1, 1, CRITICAL_BYTES)); warnings.finish();
  warnings.begin(); assert(warnings.observe(1, 2, CRITICAL_BYTES)); warnings.finish();
  Warnings full; full.begin();
  for (size_t i = 1; i <= CAPACITY; ++i) assert(!full.observe(i, uint32_t(i), 4000));
  assert(full.observe(1000, 1000, 0)); assert(!full.observe(0, 1, 0)); full.finish();
  assert(due(5000, 0, SAMPLE_MS) && !due(4999, 0, SAMPLE_MS));
  assert(due(4000, UINT32_MAX - 999, SAMPLE_MS));
  assert(!due(3999, UINT32_MAX - 999, SAMPLE_MS));
  puts("PASS: task health fixed capacity, bounded names, identity reuse, warning thresholds, removal, full ledger, timer wrap");
}
