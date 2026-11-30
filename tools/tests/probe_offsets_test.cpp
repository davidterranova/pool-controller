// Host tests for probe_offsets.h (Pool/Pad/Outdoor Probe Offset, kept by probe): `make firmware-test` compiles and
// runs them in the ESPHome image.
#include "../../probe_offsets.h"

#include <cmath>
#include <cstdio>

using namespace probe_calibration;

static int failures = 0;
#define EXPECT(cond)                                              \
  do {                                                            \
    if (!(cond)) {                                                \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
      failures++;                                                 \
    }                                                             \
  } while (0)

int main() {
  const uint64_t A = 0x28aa000000000001, B = 0x28bb000000000002, C = 0x28cc000000000003;
  uint64_t roles[] = {A, B, 0};

  // Nothing set: every probe reads as is, and « no probe » has no offset.
  Addresses ta{};
  Offsets to{};
  EXPECT(get(ta, to, A) == 0.0f);
  EXPECT(get(ta, to, 0) == 0.0f);
  EXPECT(set(ta, to, 0, 1.0f, roles, 3) == 0.0f);

  // Kept to the tenth, by probe.
  EXPECT(set(ta, to, A, 0.25f, roles, 3) == 0.3f);
  EXPECT(set(ta, to, B, -1.2f, roles, 3) == -1.2f);
  EXPECT(get(ta, to, A) == 0.3f);
  EXPECT(get(ta, to, B) == -1.2f);

  // A swap of roles changes nothing: the offset is the probe's.
  uint64_t swapped[] = {B, A, 0};
  EXPECT(get(ta, to, swapped[0]) == -1.2f);
  EXPECT(get(ta, to, swapped[1]) == 0.3f);

  // Set again: the same slot. Back to 0: the slot is freed, never « -0 ».
  EXPECT(set(ta, to, A, 0.5f, roles, 3) == 0.5f);
  int used = 0;
  for (int i = 0; i < SLOTS; i++) used += ta[i] != 0;
  EXPECT(used == 2);
  EXPECT(set(ta, to, A, -0.04f, roles, 3) == 0.0f);
  EXPECT(!std::signbit(get(ta, to, A)));
  used = 0;
  for (int i = 0; i < SLOTS; i++) used += ta[i] != 0;
  EXPECT(used == 1);

  // Full: a probe with no role gives up its slot; the roles' probes keep theirs.
  Addresses fa{};
  Offsets fo{};
  for (int i = 0; i < SLOTS; i++) set(fa, fo, 0x1000 + i, 1.0f, roles, 3);
  uint64_t held[] = {0x1000, 0x1001, 0};
  Evicted evicted;
  EXPECT(set(fa, fo, C, 2.0f, held, 3, &evicted) == 2.0f);
  EXPECT(evicted.address == 0x1002 && evicted.offset == 1.0f);  // told who lost what
  EXPECT(get(fa, fo, C) == 2.0f);
  EXPECT(get(fa, fo, 0x1000) == 1.0f);
  EXPECT(get(fa, fo, 0x1001) == 1.0f);
  EXPECT(get(fa, fo, 0x1002) == 0.0f);  // the first spare went

  // A free slot or the probe's own: nobody is evicted.
  Evicted none;
  EXPECT(set(fa, fo, C, 2.5f, held, 3, &none) == 2.5f);
  EXPECT(none.address == 0);
  Evicted none_free;
  EXPECT(set(ta, to, C, 0.7f, roles, 3, &none_free) == 0.7f);
  EXPECT(none_free.address == 0);

  if (failures) return 1;
  std::printf("probe_offsets_test: ok\n");
  return 0;
}
