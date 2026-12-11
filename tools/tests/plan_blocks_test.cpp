// Host tests for plan_blocks.h (today's plan recomputed during the day keeps the hours already gone): `make
// firmware-test` compiles and runs them in the ESPHome image.
#include "../../plan_blocks.h"

#include <cstdio>

using namespace plan_blocks;

static int failures = 0;
#define EXPECT(cond)                                              \
  do {                                                            \
    if (!(cond)) {                                                \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
      failures++;                                                 \
    }                                                             \
  } while (0)

// Minutes of the day -> epoch seconds on a fixed day.
static const time_t DAY = 1796000000 - 1796000000 % 86400;
static time_t at(int h, int m, int s = 0) { return DAY + h * 3600 + m * 60 + s; }
static const time_t MIDNIGHT = DAY + 86400;
static const time_t SUNRISE = at(8, 8);

static bool same(const Span &a, time_t s, time_t e) { return a.start == s && a.end == e; }
static time_t hours_s(const Plan &p) { return p.b1.end - p.b1.start + p.b2.end - p.b2.start; }

int main() {
  // 2026-12-11, as it happened: planned at midnight from yesterday's water (4.27 h), the pump ran 08:08-09:33 and
  // started block 2 at 12:57. At 13:20:51 the offset went from 1.75 to 1.5 and « Appliquer » recomputed from the live
  // water (5 h): 08:08-09:48 and 12:28-15:48. The morning and block 2's start stay as they ran.
  {
    Plan before{{at(8, 8), at(9, 33)}, {at(12, 57), at(15, 48)}};
    Plan fresh{{at(8, 8), at(9, 48)}, {at(12, 28), at(15, 48)}};
    Plan k = keep_past(before, fresh, at(13, 20, 51), SUNRISE);
    EXPECT(same(k.b1, at(8, 8), at(9, 33)));
    EXPECT(same(k.b2, at(12, 57), at(15, 48)));
  }

  // Only the offset changes during block 2: its start stays, its end is the new plan's.
  {
    Plan before{{at(8, 0), at(9, 30)}, {at(13, 0), at(16, 0)}};
    Plan fresh{{at(8, 0), at(9, 30)}, {at(12, 45), at(15, 45)}};
    Plan k = keep_past(before, fresh, at(14, 0), SUNRISE);
    EXPECT(same(k.b1, at(8, 0), at(9, 30)));
    EXPECT(same(k.b2, at(13, 0), at(15, 45)));
  }

  // Before sunrise nothing has passed: the new plan as it is.
  {
    Plan before{{at(8, 0), at(9, 30)}, {at(13, 0), at(16, 0)}};
    Plan fresh{{at(8, 0), at(10, 0)}, {at(12, 0), at(16, 0)}};
    Plan k = keep_past(before, fresh, at(6, 0), SUNRISE);
    EXPECT(same(k.b1, at(8, 0), at(10, 0)));
    EXPECT(same(k.b2, at(12, 0), at(16, 0)));
  }

  // Between the blocks: block 1 stays, block 2 is the new one.
  {
    Plan before{{at(8, 0), at(9, 30)}, {at(13, 0), at(16, 0)}};
    Plan fresh{{at(8, 0), at(9, 30)}, {at(12, 0), at(15, 0)}};
    Plan k = keep_past(before, fresh, at(11, 0), SUNRISE);
    EXPECT(same(k.b1, at(8, 0), at(9, 30)));
    EXPECT(same(k.b2, at(12, 0), at(15, 0)));
  }

  // The new block 2 would have started already, the old one hadn't: it starts now (the hour gone is not counted).
  {
    Plan before{{at(8, 0), at(9, 30)}, {at(13, 0), at(16, 0)}};
    Plan fresh{{at(8, 0), at(9, 30)}, {at(11, 0), at(14, 0)}};
    Plan k = keep_past(before, fresh, at(12, 0), SUNRISE);
    EXPECT(same(k.b2, at(12, 0), at(14, 0)));
    EXPECT(hours_s(k) == 90 * 60 + 2 * 3600);
  }

  // The offset moves block 2 later while it runs: the pump doesn't stop to start again, it runs the new block's 3 h on.
  {
    Plan before{{at(8, 0), at(9, 30)}, {at(11, 30), at(14, 30)}};
    Plan fresh{{at(8, 0), at(9, 30)}, {at(13, 30), at(16, 30)}};
    Plan k = keep_past(before, fresh, at(12, 0), SUNRISE);
    EXPECT(same(k.b1, at(8, 0), at(9, 30)));
    EXPECT(same(k.b2, at(11, 30), at(15, 0)));
  }

  // Both blocks over, a longer day applied: no block left today, the day stays as it ran.
  {
    Plan before{{at(8, 0), at(9, 30)}, {at(12, 0), at(15, 0)}};
    Plan fresh{{at(8, 0), at(9, 30)}, {at(12, 0), at(16, 30)}};
    Plan k = keep_past(before, fresh, at(16, 0), SUNRISE);
    EXPECT(same(k.b1, at(8, 0), at(9, 30)));
    EXPECT(same(k.b2, at(12, 0), at(15, 0)));
  }

  // Block 1 over and the new one longer: its remaining half hour goes before block 2.
  {
    Plan before{{at(8, 0), at(9, 0)}, {at(13, 0), at(16, 0)}};
    Plan fresh{{at(8, 0), at(10, 0)}, {at(13, 0), at(16, 0)}};
    Plan k = keep_past(before, fresh, at(9, 30), SUNRISE);
    EXPECT(same(k.b1, at(8, 0), at(9, 0)));
    EXPECT(same(k.b2, at(12, 30), at(16, 0)));
  }

  // During block 1, the new plan's block 1 is longer: it goes on to the new end.
  {
    Plan before{{at(8, 0), at(9, 0)}, {at(13, 0), at(16, 0)}};
    Plan fresh{{at(8, 0), at(10, 0)}, {at(13, 0), at(16, 0)}};
    Plan k = keep_past(before, fresh, at(8, 30), SUNRISE);
    EXPECT(same(k.b1, at(8, 0), at(10, 0)));
    EXPECT(same(k.b2, at(13, 0), at(16, 0)));
  }

  // 0 h applied during block 2: it stops now, what ran stays.
  {
    Plan before{{at(8, 0), at(9, 0)}, {at(12, 0), at(15, 0)}};
    Plan fresh{{SUNRISE, SUNRISE}, {at(14, 0), at(14, 0)}};
    Plan k = keep_past(before, fresh, at(13, 0), SUNRISE);
    EXPECT(same(k.b1, at(8, 0), at(9, 0)));
    EXPECT(same(k.b2, at(12, 0), at(13, 0)));
  }

  // One block (block 2 folded into block 1) stays one block, in the folded form.
  {
    Plan before{{at(8, 0), at(14, 0)}, {at(14, 0), at(14, 0)}};
    Plan fresh{{at(8, 0), at(15, 0)}, {at(15, 0), at(15, 0)}};
    Plan k = keep_past(before, fresh, at(10, 0), SUNRISE);
    EXPECT(same(k.b1, at(8, 0), at(15, 0)));
    EXPECT(same(k.b2, at(15, 0), at(15, 0)));
  }

  // Nothing ran and nothing is planned: the empty plan at sunrise, as a fresh plan of 0 h.
  {
    Plan before{{SUNRISE, SUNRISE}, {at(14, 0), at(14, 0)}};
    Plan fresh{{SUNRISE, SUNRISE}, {at(14, 0), at(14, 0)}};
    Plan k = keep_past(before, fresh, at(10, 0), SUNRISE);
    EXPECT(same(k.b1, SUNRISE, SUNRISE));
    EXPECT(same(k.b2, SUNRISE, SUNRISE));
  }

  // A late block that goes on keeps the new plan's hours and stays within the day.
  {
    Plan before{{at(8, 0), at(9, 0)}, {at(20, 0), at(23, 0)}};
    Plan fresh{{at(8, 0), at(9, 0)}, {at(22, 0), at(24, 0)}};
    Plan k = keep_past(before, fresh, at(21, 0), SUNRISE);
    EXPECT(same(k.b2, at(20, 0), at(23, 0)));
    EXPECT(k.b2.end <= MIDNIGHT);
  }

  // Four pieces (block 2 running, the new plan's two blocks both later): both join the running block.
  {
    Plan before{{at(8, 0), at(9, 0)}, {at(10, 0), at(12, 0)}};
    Plan fresh{{at(10, 45), at(11, 0)}, {at(13, 0), at(14, 0)}};
    Plan k = keep_past(before, fresh, at(10, 30), SUNRISE);
    EXPECT(same(k.b1, at(8, 0), at(9, 0)));
    EXPECT(same(k.b2, at(10, 0), at(11, 45)));
  }

  if (failures) {
    std::printf("plan_blocks: %d failure(s)\n", failures);
    return 1;
  }
  std::printf("plan_blocks: all tests passed\n");
  return 0;
}
