/*
 * The log history on the page: the pure parts (no DOM, no network), unit-tested in test/log-history.test.mjs.
 *
 * The S3 build keeps its last 24 h of logs in a flash partition, restarts included (components/log_history), and
 * answers
 *
 *   GET /log/history[?after=N]   JSON lines, oldest first: {"seq":N,"boot":B,"up":<ms>,"utc":<s or null>,"lvl":0-7,"line":"…"}
 *
 * while the live log is the event stream's `log` events, whose id is the controller's uptime in ms (the same number
 * as `up`) and whose text is the same line. esphome-hass.js fetches the history once the stream is open and again
 * after a reconnect (`?after=` the last seq it holds). A line the stream delivered while the fetch was under way is
 * in both: it's told by its boot, its uptime and its text, and kept once. `up` restarts with each boot, so the
 * live lines (which are all of the boot that is running) are only ever matched against that boot's history.
 * A divider marks where the boot changes.
 *
 * A firmware without the component answers 404: nothing here runs, the page shows the live log as before.
 */

const ANSI = /\x1b\[[0-9;]*m/g;
const LEVELS = { E: "error", W: "warn", I: "info", C: "config", D: "debug", V: "verbose" };

/** How many lines the page keeps: the live log's 500 as before, a build with history holds its day (≈ 28,000 lines fill its partition). */
export const LIVE_MAX = 500;
export const HISTORY_MAX = 30000;
/** The log box draws the newest of them. */
export const RENDER_MAX = 5000;
export const logMax = (hasHistory) => (hasHistory ? HISTORY_MAX : LIVE_MAX);

/** Two copies of a line differ by at most this in uptime: web_server and the history each read the clock. */
const SAME_LINE_MS = 2;

/** The same text from both sources: an event stream reads CR and CRLF as LF, so a line with one comes back changed. */
export const normalise = (raw) => String(raw).replace(/\r\n?/g, "\n");

/** A log line as ESPHome writes it, ANSI colours and all: « [I][tag:123]: message » -> its level, tag and message. */
export function parseLine(raw) {
  const text = String(raw).replace(ANSI, "");
  const m = /^\[([EWICDV])\]\[([^\]]*)\](?:\[[^\]]*\])?:\s?([\s\S]*)$/.exec(text);
  return { level: m ? LEVELS[m[1]] : "info", tag: m ? m[2] : "", msg: m ? m[3] : text };
}

/**
 * The body of GET /log/history: its lines, oldest first, as {seq, boot, up, utc, lvl, line}. A line that isn't a log
 * entry is skipped, such as the last one of a response cut short.
 */
export function parseHistory(body) {
  const entries = [];
  for (const row of String(body).split("\n")) {
    if (!row) continue;
    let e;
    try {
      e = JSON.parse(row);
    } catch {
      continue;
    }
    if (Number.isFinite(e?.seq) && Number.isFinite(e.up) && typeof e.line === "string") {
      entries.push({
        seq: e.seq, boot: Number.isFinite(e.boot) ? e.boot : 0, up: e.up, utc: Number.isFinite(e.utc) ? e.utc : null,
        lvl: e.lvl, line: e.line,
      });
    }
  }
  return entries;
}

/** Signed distance a -> b between two uptimes of a uint32 millisecond counter, which wraps every 49 days. */
const upDelta = (a, b) => (b - a) | 0;

/** One boot's entries [from, to): their times, counted from the nearest line that has a UTC time (the next, else the previous). */
function stampBoot(entries, t, from, to, fallback) {
  let anchor = null; // the nearest known one, going back from the end, then forward
  for (let i = to - 1; i >= from; i--) {
    if (entries[i].utc !== null) {
      t[i] = entries[i].utc * 1000;
      anchor = i;
    } else if (anchor !== null) t[i] = t[anchor] - upDelta(entries[i].up, entries[anchor].up);
  }
  anchor = null;
  for (let i = from; i < to; i++) {
    if (entries[i].utc !== null) anchor = i;
    else if (t[i] === null) {
      t[i] = anchor !== null ? t[anchor] + upDelta(entries[anchor].up, entries[i].up)
        : fallback ? fallback.nowMs - upDelta(entries[i].up, fallback.uptimeMs) : null;
    }
  }
}

/**
 * When each entry was logged, as epoch ms in the page's clock, or null when it can't be told. An entry's own UTC time
 * when the controller had one; else counted from the nearest line of the same boot that has one, by their uptimes
 * (uptimes of two boots can't be compared); else, for the boot that is running (the newest entry's), from the
 * controller's uptime now (`uptimeMs`) and the page's clock (`nowMs`): a controller whose clock was never set.
 * A line of an earlier boot with no UTC time anywhere in its boot has no time.
 */
export function stampEntries(entries, { nowMs, uptimeMs }) {
  const t = entries.map(() => null);
  const running = entries.length ? entries[entries.length - 1].boot : null;
  for (let from = 0; from < entries.length; ) {
    let to = from;
    while (to < entries.length && entries[to].boot === entries[from].boot) to++;
    stampBoot(entries, t, from, to, entries[from].boot === running ? { nowMs, uptimeMs } : null);
    from = to;
  }
  return t;
}

/** A line of the page's log from a history entry, stamped `t` (epoch ms, or null). */
export function fromHistory(entry, t) {
  return { ...parseLine(entry.line), t, up: entry.up, seq: entry.seq, boot: entry.boot, raw: normalise(entry.line), live: false };
}

/** A line of the page's log from a `log` event: `id` is its event id, the controller's uptime in ms (or ""). Its boot is learnt when a history arrives. */
export function fromLive(data, id, t) {
  const up = id === "" || id == null ? null : Number(id);
  return { ...parseLine(data), t, up: Number.isFinite(up) ? up : null, seq: null, boot: null, raw: normalise(data), live: true };
}

/**
 * The page's log once a history arrived. `logs` is what the page holds, of which the lines from `liveStart` on came
 * from the stream that is now open; `fetched` are the history's new entries as lines (fromHistory), oldest first;
 * `knownBoot` is the running boot as the page last knew it (null: not yet): that of the lines the previous stream delivered.
 *
 * The result is {lines, liveStart, boot}: the lines held before this stream, then the fetched ones, then this
 * stream's own (from liveStart on), and the running boot, which is the newest fetched line's. This stream's live
 * lines are of that boot: they are told so here. A fetched line the page already holds is kept once: from an earlier
 * stream (it was the reconnect's gap and more), the held one stays; from this stream (its first lines arrived while the
 * fetch was under way), the fetched one replaces it. A line is the same as another of the same boot, with the same
 * text and an uptime within SAME_LINE_MS, each used once, so a message the controller repeats keeps its repeats.
 */
export function mergeHistory(logs, liveStart, fetched, knownBoot = null) {
  const boot = fetched.length ? fetched[fetched.length - 1].boot : knownBoot;
  // Lines the previous stream delivered after its own history arrived don't know their boot yet: the one it knew.
  const before = logs.slice(0, liveStart).map((l) => (l.boot === null && knownBoot !== null ? { ...l, boot: knownBoot } : l));
  const stream = logs.slice(liveStart).map((l) => (l.boot === null && boot !== null ? { ...l, boot } : l));
  const byText = (lines) => {
    const m = new Map();
    lines.forEach((l, i) => {
      if (l.up === null || l.boot === null) return;
      if (!m.has(l.raw)) m.set(l.raw, []);
      m.get(l.raw).push(i);
    });
    return m;
  };
  const claim = (index, lines, used, f) => {
    for (const i of index.get(f.raw) ?? []) {
      if (!used.has(i) && lines[i].boot === f.boot && Math.abs(upDelta(lines[i].up, f.up)) <= SAME_LINE_MS) {
        used.add(i);
        return true;
      }
    }
    return false;
  };
  const beforeIndex = byText(before), streamIndex = byText(stream);
  const beforeUsed = new Set(), streamUsed = new Set();
  const added = [];
  for (const f of fetched) {
    if (claim(beforeIndex, before, beforeUsed, f)) continue;
    claim(streamIndex, stream, streamUsed, f);
    added.push(f);
  }
  return {
    lines: [...before, ...added, ...stream.filter((_, i) => !streamUsed.has(i))],
    liveStart: before.length + added.length,
    boot,
  };
}

/** A « restart » divider, with its count when there were several. */
const restart = (index, count) => (count > 1 ? { index, kind: "restart", count } : { index, kind: "restart" });

/**
 * The dividers of a log, as [{index, kind, count?}], drawn before the line at `index` of the lines `show` keeps (all by
 * default):
 *   « restart » before the first line shown after a restart (after the last one shown, when none is yet), `count`
 *   when there were several since the line before it; `pending`: a restart no line has followed yet. A restart is
 *   where the boot changes from one line to the next (a line of a boot not known yet doesn't count), or, where the
 *   boots can't tell, a line marked `restart`: the first of a stream the controller reopened with an uptime lower
 *   than the page had seen (esphome-hass.js), as on a firmware without a history. They are counted on every line,
 *   shown or not, so a filter (warnings, errors) keeps them all.
 *   « earlier » before the first line shown that came live, when a history line shown precedes it.
 */
export function dividers(lines, show = () => true, pending = false) {
  const out = [];
  const shown = [];
  let boot = null, restarts = 0;
  for (const l of lines) {
    const known = l.boot !== null;
    if (known && boot !== null) {
      if (l.boot !== boot) restarts++;
    } else if (l.restart) restarts++;
    if (known) boot = l.boot;
    if (!show(l)) continue;
    if (restarts) out.push(restart(shown.length, restarts));
    restarts = 0;
    shown.push(l);
  }
  // after the last line shown: restarts the lines since (hidden, or none yet: `pending`) came after
  if (pending) restarts++;
  if (restarts && shown.length) out.push(restart(shown.length, restarts));
  const firstLive = shown.findIndex((l) => l.live);
  if (firstLive > 0 && shown.slice(0, firstLive).some((l) => !l.live)) out.push({ index: firstLive, kind: "earlier" });
  return out.sort((a, b) => a.index - b.index);
}
