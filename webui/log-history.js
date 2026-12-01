/*
 * The log history on the page: the pure parts (no DOM, no network), unit-tested in test/log-history.test.mjs.
 *
 * The S3 build keeps its last hour of logs in PSRAM (components/log_history) and answers
 *
 *   GET /log/history[?after=N]   JSON lines, oldest first: {"seq":N,"up":<ms>,"utc":<s or null>,"lvl":0-7,"line":"…"}
 *
 * while the live log is the event stream's `log` events, whose id is the controller's uptime in ms (the same number
 * as `up`) and whose text is the same line. esphome-hass.js fetches the history once the stream is open and again
 * after a reconnect (`?after=` the last seq it holds). A line the stream delivered while the fetch was under way is
 * in both: it's told by its uptime and its text, and kept once.
 *
 * A firmware without the component answers 404: nothing here runs, the page shows the live log as before.
 */

const ANSI = /\x1b\[[0-9;]*m/g;
const LEVELS = { E: "error", W: "warn", I: "info", C: "config", D: "debug", V: "verbose" };

/** How many lines the page keeps: the live log's 500 as before, a build with history holds its hour. */
export const LIVE_MAX = 500;
export const HISTORY_MAX = 6000;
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
 * The body of GET /log/history: its lines, oldest first, as {seq, up, utc, lvl, line}. A line that isn't a log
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
      entries.push({ seq: e.seq, up: e.up, utc: Number.isFinite(e.utc) ? e.utc : null, lvl: e.lvl, line: e.line });
    }
  }
  return entries;
}

/** Signed distance a -> b between two uptimes of a uint32 millisecond counter, which wraps every 49 days. */
const upDelta = (a, b) => (b - a) | 0;

/**
 * When each entry was logged, as epoch ms, in the page's clock: its own UTC time when the controller had one; else
 * counted from the nearest entry that has one (the next, else the previous) by their uptimes; else, a controller
 * whose clock was never set, from its uptime now (`uptimeMs`) and the page's clock (`nowMs`).
 */
export function stampEntries(entries, { nowMs, uptimeMs }) {
  const t = entries.map((e) => (e.utc === null ? null : e.utc * 1000));
  let anchor = null; // the nearest known one, going back from the end, then forward
  for (let i = entries.length - 1; i >= 0; i--) {
    if (t[i] !== null) anchor = i;
    else if (anchor !== null) t[i] = t[anchor] - upDelta(entries[i].up, entries[anchor].up);
  }
  anchor = null;
  for (let i = 0; i < entries.length; i++) {
    if (t[i] !== null && entries[i].utc !== null) anchor = i;
    else if (t[i] === null) t[i] = anchor !== null ? t[anchor] + upDelta(entries[anchor].up, entries[i].up) : nowMs - upDelta(entries[i].up, uptimeMs);
  }
  return t;
}

/** A line of the page's log from a history entry, stamped `t`. */
export function fromHistory(entry, t) {
  return { ...parseLine(entry.line), t, up: entry.up, seq: entry.seq, raw: normalise(entry.line), live: false };
}

/** A line of the page's log from a `log` event: `id` is its event id, the controller's uptime in ms (or ""). */
export function fromLive(data, id, t) {
  const up = id === "" || id == null ? null : Number(id);
  return { ...parseLine(data), t, up: Number.isFinite(up) ? up : null, seq: null, raw: normalise(data), live: true };
}

/**
 * The page's log once a history arrived. `logs` is what the page holds, of which the lines from `liveStart` on came
 * from the stream that is now open; `fetched` are the history's new entries as lines (fromHistory), oldest first.
 *
 * The result is {lines, liveStart}: the lines held before this stream, then the fetched ones, then this stream's
 * own (from liveStart on). A fetched line
 * the page already holds is kept once: from an earlier stream (it was the reconnect's gap and more), the held one
 * stays; from this stream (its first lines arrived while the fetch was under way), the fetched one replaces it.
 * A line is the same as another with the same text and an uptime within SAME_LINE_MS, each used once, so a message
 * the controller repeats keeps its repeats.
 */
export function mergeHistory(logs, liveStart, fetched) {
  const before = logs.slice(0, liveStart);
  const stream = logs.slice(liveStart);
  const byText = (lines) => {
    const m = new Map();
    lines.forEach((l, i) => {
      if (l.up === null) return;
      if (!m.has(l.raw)) m.set(l.raw, []);
      m.get(l.raw).push(i);
    });
    return m;
  };
  const claim = (index, lines, used, f) => {
    for (const i of index.get(f.raw) ?? []) {
      if (!used.has(i) && Math.abs(upDelta(lines[i].up, f.up)) <= SAME_LINE_MS) {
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
  };
}

/** Where the « Earlier » divider goes: the index of the first line that came live, when a history line precedes it; -1 otherwise. */
export function dividerAt(lines) {
  const firstLive = lines.findIndex((l) => l.live);
  return firstLive > 0 && lines.slice(0, firstLive).some((l) => !l.live) ? firstLive : -1;
}
