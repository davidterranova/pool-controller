#pragma once
// Today's plan recomputed during the day (evaluate_speed's Part 1 in
// pool-controller.yaml): « Appliquer » after a filtration setting changed,
// « Recompute Schedule Now », a new position or timezone. Plain C++, no
// ESPHome, so tools/tests/ can run it on a host.
//
// A recompute sizes a whole new day: from sunrise, with the water temperature
// of now. Stored as is, it would rewrite the hours already gone: « Plan du
// jour » would show a block 1 that ended later than the pump stopped, a block 2
// that started before it did, and Planned Filtration Hours (the blocks' sum)
// would count time that never ran. So the part of the day that has passed
// keeps the plan that ran, and only the rest takes the new one:
//
//   kept = (before, until now) + (fresh, from now on)
//
// Pieces that touch join: a block running now goes on into the new plan's
// block, with the same start (its boost pulses keep their rhythm).
//
// The day has two blocks. When that leaves three or more pieces, the first one
// that starts from now on gives its time to a neighbour, so the day's hours
// stay those the pieces add up to:
//   - a block still running now goes on that much longer (the pump doesn't
//     stop to start again later);
//   - else the next block starts that much earlier (it can: the piece lay
//     between now and that block);
//   - else (both of the day's blocks are over) it's dropped: the day has no
//     block left for it, and tomorrow's plan takes the new settings.

#include <ctime>
#include <initializer_list>

namespace plan_blocks {

/// [start, end) in epoch seconds; empty when end <= start.
struct Span {
  time_t start = 0;
  time_t end = 0;
};

/// The two blocks evaluate_speed stores. Block 2 folded into block 1 is an
/// empty block 2 at block 1's end.
struct Plan {
  Span b1;
  Span b2;
};

namespace detail {

struct Pieces {
  Span p[4];
  int n = 0;

  void add(time_t s, time_t e) {
    if (e > s && n < 4) p[n++] = {s, e};
  }
  void remove(int i) {
    for (int j = i; j + 1 < n; j++) p[j] = p[j + 1];
    n--;
  }
  /// Sorted by start, overlapping or touching pieces joined.
  void normalize() {
    for (int i = 1; i < n; i++)
      for (int j = i; j > 0 && p[j].start < p[j - 1].start; j--) {
        Span t = p[j];
        p[j] = p[j - 1];
        p[j - 1] = t;
      }
    int m = 0;
    for (int i = 0; i < n; i++) {
      if (m > 0 && p[i].start <= p[m - 1].end) {
        if (p[i].end > p[m - 1].end) p[m - 1].end = p[i].end;
      } else {
        p[m++] = p[i];
      }
    }
    n = m;
  }
};

}  // namespace detail

/// Today's plan after a recompute at `now`: `before` (today's plan so far) up to
/// now, `fresh` (the recompute's whole day, within today) from now on.
/// `sunrise` places the day's empty block 1 when nothing is left at all, as a
/// fresh plan of 0 h has it. Moving a piece never reaches past fresh's last end
/// (it only fills time between now and that end), so never into tomorrow.
inline Plan keep_past(const Plan &before, const Plan &fresh, time_t now, time_t sunrise) {
  detail::Pieces k;
  for (const Span &b : {before.b1, before.b2}) k.add(b.start, b.end < now ? b.end : now);
  for (const Span &b : {fresh.b1, fresh.b2}) k.add(b.start > now ? b.start : now, b.end);
  k.normalize();

  // A piece that starts before now has its past in it: never moved. A piece
  // starting at or after now is all future.
  while (k.n > 2) {
    int i = 0;
    while (i < k.n && k.p[i].start < now) i++;
    if (i == k.n) break;  // can't happen: at most two pieces lie before now
    time_t len = k.p[i].end - k.p[i].start;
    k.remove(i);
    if (i > 0 && k.p[i - 1].end >= now) {
      k.p[i - 1].end += len;
    } else if (i < k.n) {
      k.p[i].start -= len;  // still >= now: the piece fit between now and this block
    }
    k.normalize();
  }

  Plan out;
  if (k.n == 0) {
    out.b1 = {sunrise, sunrise};
    out.b2 = {sunrise, sunrise};
  } else {
    out.b1 = k.p[0];
    out.b2 = k.n > 1 ? k.p[1] : Span{k.p[0].end, k.p[0].end};
  }
  return out;
}

}  // namespace plan_blocks
