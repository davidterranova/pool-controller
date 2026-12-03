#pragma once
// Which water temperature the day's filtration plan is sized from
// (evaluate_speed's Part 1 in pool-controller.yaml). Plain C++, no ESPHome, so
// tools/tests/ can run it on a host.
//
// The Pool Return probe sits on the return pipe: it reads the pool only while
// water flows. With the pump stopped it drifts toward the equipment pad's
// temperature, and the plan is computed at midnight, usually hours after the
// last block ended. So, in order:
//   1. flowing  the live reading, when the pump has run for FLOW_MS (the water
//               min/max's rule: the probe's 5-sample median is all flushed pipe);
//   2. history  the midpoint of the newest closed day's water min/max (taken
//               the same way), at most MAX_AGE_DAYS old;
//   3. current  the live reading anyway: a fresh install, or no day measured
//               lately. Pad-biased, but the only reading there is.
// No reading at all: no plan yet, the caller retries on its next tick.

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

namespace plan_temperature {

/// How long the pump runs before the return pipe holds pool water.
constexpr uint32_t FLOW_MS = 10UL * 60UL * 1000UL;
/// The oldest closed day whose water range still sizes a plan.
constexpr int32_t MAX_AGE_DAYS = 7;
/// "Not measured" in the water min/max (tenths of a degree).
constexpr int16_t NO_READING = INT16_MIN;

/// Stored in a restored uint8_t global: never renumber.
enum Source : uint8_t { NONE = 0, FLOWING = 1, HISTORY = 2, CURRENT = 3 };

struct Choice {
  float celsius = NAN;
  uint8_t source = NONE;
  uint32_t date = 0;  // HISTORY: the day (YYYYMMDD) whose range was used
};

/// Days since 1970-01-01 of a YYYYMMDD date (H. Hinnant's days_from_civil).
inline int32_t days_from_civil(uint32_t ymd) {
  int y = ymd / 10000, m = ymd / 100 % 100, d = ymd % 100;
  y -= m <= 2;
  int era = (y >= 0 ? y : y - 399) / 400, yoe = y - era * 400;
  int doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
  return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

/// Whether the pump started `pump_started_ms` ago (0: stopped) has flushed the pipe.
inline bool flowing(uint32_t pump_started_ms, uint32_t now_ms) {
  return pump_started_ms != 0 && now_ms - pump_started_ms >= FLOW_MS;
}

/// The temperature to size today's plan from. `dates`, `mins` and `maxs` are
/// the closed days' history, newest first (date 0: empty slot; min/max in
/// tenths of a degree, NO_READING when the water wasn't measured).
inline Choice choose(float live, bool is_flowing, uint32_t today, const uint32_t *dates,
                     const int16_t *mins, const int16_t *maxs, int days) {
  Choice c;
  if (is_flowing && !std::isnan(live)) {
    c.celsius = live;
    c.source = FLOWING;
    return c;
  }
  if (today != 0) {
    int32_t today_n = days_from_civil(today);
    for (int i = 0; i < days; i++) {
      if (dates[i] == 0 || mins[i] == NO_READING || maxs[i] == NO_READING) continue;
      int32_t age = today_n - days_from_civil(dates[i]);
      if (age < 1 || age > MAX_AGE_DAYS) continue;
      c.celsius = (mins[i] + maxs[i]) / 20.0f;
      c.source = HISTORY;
      c.date = dates[i];
      return c;
    }
  }
  if (!std::isnan(live)) {
    c.celsius = live;
    c.source = CURRENT;
  }
  return c;
}

/// Plan Temperature Source's state: `flowing`, `history:YYYY-MM-DD`,
/// `current`, or `--` before a first plan. Codes, translated by the UIs.
inline std::string code(uint8_t source, uint32_t date) {
  switch (source) {
    case FLOWING:
      return "flowing";
    case HISTORY: {
      char buf[24];
      std::snprintf(buf, sizeof buf, "history:%04u-%02u-%02u", (unsigned) (date / 10000),
                    (unsigned) (date / 100 % 100), (unsigned) (date % 100));
      return buf;
    }
    case CURRENT:
      return "current";
    default:
      return "--";
  }
}

}  // namespace plan_temperature
