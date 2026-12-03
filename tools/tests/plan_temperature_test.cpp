// Host tests for plan_temperature.h (the water temperature the day's plan is sized from): `make firmware-test`
// compiles and runs them in the ESPHome image.
#include "../../plan_temperature.h"

#include <cmath>
#include <cstdio>

using namespace plan_temperature;

static int failures = 0;
#define EXPECT(cond)                                              \
  do {                                                            \
    if (!(cond)) {                                                \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
      failures++;                                                 \
    }                                                             \
  } while (0)

static bool near(float a, float b) { return std::fabs(a - b) < 0.001f; }

int main() {
  const uint32_t TODAY = 20261203;
  const int16_t X = NO_READING;

  // Fresh install: no history at all, the pump stopped -> the current reading.
  {
    uint32_t dates[7] = {};
    int16_t mins[7] = {X, X, X, X, X, X, X}, maxs[7] = {X, X, X, X, X, X, X};
    Choice c = choose(14.5f, false, TODAY, dates, mins, maxs, 7);
    EXPECT(c.source == CURRENT);
    EXPECT(near(c.celsius, 14.5f));
    EXPECT(code(c.source, c.date) == "current");
    // ...and no reading either: no plan yet.
    c = choose(NAN, false, TODAY, dates, mins, maxs, 7);
    EXPECT(c.source == NONE);
    EXPECT(std::isnan(c.celsius));
    EXPECT(code(c.source, c.date) == "--");
  }

  // Yesterday measured: the midpoint of its range, whatever the pad-biased live reading says.
  uint32_t dates[7] = {20261202, 20261201, 20261130, 0, 0, 0, 0};
  int16_t mins[7] = {241, 235, 230, X, X, X, X}, maxs[7] = {262, 250, 244, X, X, X, X};
  {
    Choice c = choose(18.0f, false, TODAY, dates, mins, maxs, 7);
    EXPECT(c.source == HISTORY);
    EXPECT(near(c.celsius, 25.15f));
    EXPECT(c.date == 20261202);
    EXPECT(code(c.source, c.date) == "history:2026-12-02");
  }

  // The pump has flushed the pipe: the live reading beats yesterday's range.
  {
    Choice c = choose(26.4f, true, TODAY, dates, mins, maxs, 7);
    EXPECT(c.source == FLOWING);
    EXPECT(near(c.celsius, 26.4f));
    EXPECT(code(c.source, c.date) == "flowing");
    // Flowing but the probe failed: back to the history.
    c = choose(NAN, true, TODAY, dates, mins, maxs, 7);
    EXPECT(c.source == HISTORY);
  }

  // Yesterday not measured (a 0 h plan, the pump never ran 10 min): the newest day that was.
  {
    int16_t mins2[7] = {X, 235, 230, X, X, X, X}, maxs2[7] = {X, 250, 244, X, X, X, X};
    Choice c = choose(18.0f, false, TODAY, dates, mins2, maxs2, 7);
    EXPECT(c.source == HISTORY);
    EXPECT(c.date == 20261201);
    EXPECT(near(c.celsius, 24.25f));
    // Only one end measured is no range.
    int16_t mins3[7] = {241, X, X, X, X, X, X}, maxs3[7] = {X, X, X, X, X, X, X};
    c = choose(18.0f, false, TODAY, dates, mins3, maxs3, 7);
    EXPECT(c.source == CURRENT);
  }

  // Too old (the device was off for weeks), or not closed yet (today): the current reading.
  {
    uint32_t old[7] = {20261125, 20261120, 0, 0, 0, 0, 0};
    Choice c = choose(18.0f, false, TODAY, old, mins, maxs, 7);
    EXPECT(c.source == CURRENT);
    uint32_t seven[7] = {20261126, 0, 0, 0, 0, 0, 0};  // exactly 7 days: still used
    c = choose(18.0f, false, TODAY, seven, mins, maxs, 7);
    EXPECT(c.source == HISTORY);
    uint32_t same_day[7] = {TODAY, 0, 0, 0, 0, 0, 0};
    c = choose(18.0f, false, TODAY, same_day, mins, maxs, 7);
    EXPECT(c.source == CURRENT);
    // No clock date: no history either.
    c = choose(18.0f, false, 0, dates, mins, maxs, 7);
    EXPECT(c.source == CURRENT);
  }

  // Across a year end and a leap day.
  EXPECT(days_from_civil(20270101) - days_from_civil(20261231) == 1);
  EXPECT(days_from_civil(20280301) - days_from_civil(20280228) == 2);
  EXPECT(days_from_civil(19700101) == 0);

  // The pipe is flushed after 10 min of pumping, millis() wrap included.
  EXPECT(!flowing(0, 3600000UL));
  EXPECT(!flowing(1000, 1000 + FLOW_MS - 1));
  EXPECT(flowing(1000, 1000 + FLOW_MS));
  const uint32_t before_wrap = 0xFFFFF000UL;
  EXPECT(flowing(before_wrap, (uint32_t) (before_wrap + FLOW_MS)));

  if (failures) {
    std::printf("plan_temperature_test: %d failure(s)\n", failures);
    return 1;
  }
  std::printf("plan_temperature_test: ok\n");
  return 0;
}
