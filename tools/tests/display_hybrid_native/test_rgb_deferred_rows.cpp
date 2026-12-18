#include <algorithm>
#include <cassert>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <vector>
#include "../../benchmarks/RgbTrialDeferredRows.h"

template <int W, int H>
void exercise(unsigned seed, int frames) {
  using Damage = RgbTrialDeferredRows<W, H>;
  auto storage = std::make_unique<typename Damage::Storage>();
  Damage damage;
  damage.begin(storage.get());
  std::vector<uint16_t> a(W * H), b(W * H), expected(W * H);
  uint16_t* front = a.data();
  uint16_t* back = b.data();
  auto next = [&]() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; };
  size_t avoided = 0;
  for (int frame = 0; frame < frames; ++frame) {
    const auto old_front = std::vector<uint16_t>(front, front + W * H);
    const int rectangles = frame % 19 == 0 ? 0 : static_cast<int>(next() % 35) + 1;
    for (int r = 0; r < rectangles; ++r) {
      int x = static_cast<int>(next() % (W + 12)) - 6, y = static_cast<int>(next() % (H + 10)) - 5;
      int w = static_cast<int>(next() % (W + 7)), h = static_cast<int>(next() % (H + 7));
      if (frame % 23 == 0) { x = 0; y = 0; w = W; h = H; }
      const auto value = static_cast<uint16_t>(next());
      damage.add(x, y, w, h);
      for (int yy = std::max(y, 0); yy < std::min(y + h, H); ++yy)
        for (int xx = std::max(x, 0); xx < std::min(x + w, W); ++xx)
          back[yy * W + xx] = expected[yy * W + xx] = value;
    }
    damage.add(INT_MAX - 2, 0, 100, H);
    damage.add(INT_MIN, INT_MIN, 1, 1);
    const auto stats = damage.repair(back, front);
    avoided += stats.skipped;
    assert(std::equal(expected.begin(), expected.end(), back));
    assert(std::equal(old_front.begin(), old_front.end(), front));
    const auto second = damage.repair(back, front);
    assert(second.copied == 0 && second.skipped == 0);
    damage.finish();
    std::swap(front, back);
  }
  assert(avoided > 0);
}

int main() {
  exercise<1, 1>(0x12345678, 1000);
  exercise<31, 7>(0x8F912345, 1000);
  exercise<32, 7>(0xCAFEBABE, 1000);
  exercise<33, 7>(0x1234ABCD, 1000);
  exercise<65, 17>(0x98179385, 3000);
  exercise<800, 480>(0x3FEDC129, 300);
  using Damage = RgbTrialDeferredRows<65, 3>;
  Damage::Storage storage;
  Damage damage;
  damage.begin(&storage);
  uint16_t front[195], back[195] = {};
  std::fill(front, front + 195, uint16_t(9));
  damage.add(0, 0, 65, 3);
  damage.finish(); // back has a full previous frame missing
  // Disjoint new rectangles must NOT hide the old change in the middle gap.
  damage.add(0, 0, 5, 3);
  damage.add(60, 0, 5, 3);
  for (int y = 0; y < 3; ++y) {
    std::fill(back + y * 65, back + y * 65 + 5, uint16_t(1));
    std::fill(back + y * 65 + 60, back + y * 65 + 65, uint16_t(2));
  }
  auto s = damage.repair(back, front);
  assert(s.copied == 55 * 3 * 2 && s.skipped == 10 * 3 * 2);
  assert(back[4] == 1 && back[5] == 9 && back[59] == 9 && back[60] == 2);
  // Repeated complete coverage needs no PSRAM framebuffer-to-framebuffer copy.
  damage.finish();
  damage.add(0, 0, 65, 3);
  s = damage.repair(back, front);
  assert(s.copied == 0 && s.skipped == 65 * 3 * 2);
  std::puts("PASS: exact deferred damage, gaps, overlaps, empty/full frames, 32-bit boundaries, 7300 randomized frames incl. 800x480");
}
