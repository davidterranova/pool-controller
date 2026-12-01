// The log history's pure parts: reading /log/history, stamping its lines, and merging it with the live log.
import { test } from "node:test";
import assert from "node:assert/strict";
import {
  parseLine, parseHistory, stampEntries, fromHistory, fromLive, mergeHistory, dividerAt, normalise, logMax, LIVE_MAX,
  HISTORY_MAX,
} from "../log-history.js";

const merge = (logs, liveStart, fetched) => mergeHistory(logs, liveStart, fetched).lines;
const GREEN = (s) => `\x1b[0;32m${s}\x1b[0m`;
const entry = (seq, up, line, utc = null, lvl = 3) => ({ seq, up, utc, lvl, line });
const hist = (seq, up, line, t = 0) => fromHistory(entry(seq, up, line), t);
const live = (up, line, t = 0) => fromLive(line, String(up), t);
const texts = (lines) => lines.map((l) => l.msg);

test("a line as ESPHome writes it: level, tag and message, colours dropped", () => {
  assert.deepEqual(parseLine(GREEN("[I][wifi:123]: Connected")), { level: "info", tag: "wifi:123", msg: "Connected" });
  assert.deepEqual(parseLine("\x1b[1;31m[E][ds18b20:9]: bad CRC\x1b[0m"), { level: "error", tag: "ds18b20:9", msg: "bad CRC" });
  assert.deepEqual(parseLine("no header at all"), { level: "info", tag: "", msg: "no header at all" });
});

test("the history body is read line by line, oldest first, a damaged line skipped", () => {
  const body =
    `{"seq":1,"up":1000,"utc":1767225600,"lvl":3,"line":"a"}\n` +
    `{"seq":2,"up":1500,"utc":null,"lvl":1,"line":"b \\"q\\" \\u001b[0m"}\n` +
    `not json\n` +
    `{"seq":3,"up":"x","utc":null,"lvl":3,"line":"bad up"}\n` +
    `{"seq":4,"up":2000,"utc":null,"lvl":3,"line":"cut sho`; // a response cut short
  assert.deepEqual(parseHistory(body), [
    { seq: 1, up: 1000, utc: 1767225600, lvl: 3, line: "a" },
    { seq: 2, up: 1500, utc: null, lvl: 1, line: 'b "q" \x1b[0m' },
  ]);
  assert.deepEqual(parseHistory(""), []);
});

test("a line's time: its own UTC, else counted from the nearest line that has one", () => {
  const utc = 1767225600; // seconds
  const e = [entry(1, 1000, "a"), entry(2, 2000, "b"), entry(3, 10000, "c", utc), entry(4, 12000, "d"), entry(5, 13500, "e")];
  const t = stampEntries(e, { nowMs: 0, uptimeMs: 0 });
  assert.equal(t[2], utc * 1000);
  assert.equal(t[3], utc * 1000 + 2000, "after it, forward by the uptimes");
  assert.equal(t[4], utc * 1000 + 3500);
  assert.equal(t[1], utc * 1000 - 8000, "before the clock was set, back from the first one that has it");
  assert.equal(t[0], utc * 1000 - 9000);
});

test("a controller whose clock was never set: counted back from its uptime now, on the page's clock", () => {
  const e = [entry(1, 1000, "a"), entry(2, 4000, "b")];
  const t = stampEntries(e, { nowMs: 1_000_000, uptimeMs: 10_000 });
  assert.deepEqual(t, [1_000_000 - 9000, 1_000_000 - 6000]);
});

test("stamping survives the uptime counter's 49-day wrap", () => {
  const utc = 1767225600;
  const e = [entry(1, 0xfffffe00, "before the wrap"), entry(2, 0x00000200, "after it", utc)];
  const t = stampEntries(e, { nowMs: 0, uptimeMs: 0 });
  assert.equal(t[0], utc * 1000 - 0x400);
});

test("a history line and a live one are the same shape, told apart by `live`", () => {
  const h = hist(5, 100, GREEN("[I][a:1]: x"), 42);
  assert.deepEqual({ ...h }, { level: "info", tag: "a:1", msg: "x", t: 42, up: 100, seq: 5, raw: GREEN("[I][a:1]: x"), live: false });
  const l = fromLive(GREEN("[I][a:1]: x"), "100", 43);
  assert.equal(l.live, true);
  assert.equal(l.up, 100);
  assert.equal(l.seq, null);
  assert.equal(fromLive("x", "", 0).up, null, "no event id: nothing to match on");
  assert.equal(fromLive("x", "abc", 0).up, null);
});

test("the stream turns CR into LF: both sources compare equal", () => {
  assert.equal(normalise("a\r\nb\rc"), "a\nb\nc");
  const h = hist(1, 5, "[I][t:1]: two\r\nlines");
  const l = live(5, "[I][t:1]: two\nlines");
  assert.equal(merge([l], 0, [h]).length, 1);
});

test("first load: the history goes before the live lines, which arrived while it was fetched are not repeated", () => {
  const held = [live(3000, "[I][a:1]: three"), live(4000, "[I][a:1]: four")]; // received since the stream opened
  const fetched = [
    hist(1, 1000, "[I][a:1]: one"),
    hist(2, 2000, "[I][a:1]: two"),
    hist(3, 3000, "[I][a:1]: three"), // also came live
  ];
  const merged = merge(held, 0, fetched);
  assert.deepEqual(texts(merged), ["one", "two", "three", "four"]);
  assert.deepEqual(merged.map((l) => l.live), [false, false, false, true], "the duplicate is the history's; the live one only is new");
});

test("a reconnect: lines held from the earlier stream stay, what came in the gap is added once", () => {
  // The page held the history 1-2, then the stream delivered 3 and 4; it dropped; 5 and 6 were logged meanwhile.
  const held = [hist(1, 1000, "[I][a:1]: one"), hist(2, 2000, "[I][a:1]: two"), live(3000, "[I][a:1]: three"), live(4000, "[I][a:1]: four")];
  const fetched = [ // GET ?after=2
    hist(3, 3000, "[I][a:1]: three"),
    hist(4, 4000, "[I][a:1]: four"),
    hist(5, 5000, "[I][a:1]: five"),
    hist(6, 6000, "[I][a:1]: six"),
  ];
  // The new stream opened after 4 lines; one has arrived live (6), the fetch also has it.
  const stream = [live(6000, "[I][a:1]: six")];
  const merged = merge([...held, ...stream], held.length, fetched);
  assert.deepEqual(texts(merged), ["one", "two", "three", "four", "five", "six"]);
  assert.deepEqual(merged.map((l) => l.live), [false, false, true, true, false, false]);
});

test("a message the controller repeats is kept as many times as it came", () => {
  const same = "[I][wifi:1]: signal -60 dBm";
  const held = [live(3000, same)];
  const fetched = [hist(1, 1000, same), hist(2, 2000, same), hist(3, 3000, same)];
  const merged = merge(held, 0, fetched);
  assert.equal(merged.length, 3, "three copies, not four: the live one is the history's third");
  assert.equal(merged.filter((l) => l.live).length, 0);
});

test("the two copies of a line may differ by a millisecond or two, no more", () => {
  const line = "[I][a:1]: x";
  assert.equal(merge([live(1001, line)], 0, [hist(1, 1000, line)]).length, 1);
  assert.equal(merge([live(1002, line)], 0, [hist(1, 1000, line)]).length, 1);
  assert.equal(merge([live(1003, line)], 0, [hist(1, 1000, line)]).length, 2);
  assert.equal(merge([live(1000, "[I][a:1]: y")], 0, [hist(1, 1000, line)]).length, 2, "another text");
});

test("a live line with no event id can't be matched: it stays", () => {
  const l = fromLive("[I][a:1]: x", "", 0);
  assert.equal(merge([l], 0, [hist(1, 1000, "[I][a:1]: x")]).length, 2);
});

test("the stream's own lines start after the fetched ones", () => {
  const held = [hist(1, 1000, "[I][a:1]: one"), live(5000, "[I][a:1]: five")];
  const r = mergeHistory(held, 1, [hist(2, 2000, "[I][a:1]: two"), hist(3, 3000, "[I][a:1]: three")]);
  assert.deepEqual(texts(r.lines), ["one", "two", "three", "five"]);
  assert.equal(r.liveStart, 3);
  assert.equal(r.lines[r.liveStart].msg, "five");
});

test("nothing fetched: the page's lines are as they were; nothing held: the history alone", () => {
  const held = [live(1, "[I][a:1]: x")];
  assert.deepEqual(merge(held, 0, []), held);
  assert.equal(mergeHistory(held, 0, []).liveStart, 0);
  assert.deepEqual(texts(merge([], 0, [hist(1, 1, "[I][a:1]: y")])), ["y"]);
});

test("the divider sits before the first live line when history lines precede it", () => {
  const h = (s) => hist(1, 1, `[I][a:1]: ${s}`);
  const l = (s) => live(2, `[I][a:1]: ${s}`);
  assert.equal(dividerAt([h("a"), h("b"), l("c"), l("d")]), 2);
  assert.equal(dividerAt([l("c"), l("d")]), -1, "no history: no divider");
  assert.equal(dividerAt([h("a"), h("b")]), -1, "nothing live yet");
  assert.equal(dividerAt([]), -1);
  assert.equal(dividerAt([h("a"), l("c"), h("x"), l("y")]), 1, "once");
});

test("the page keeps 500 lines as before, an hour of history when it has one", () => {
  assert.equal(logMax(false), LIVE_MAX);
  assert.equal(LIVE_MAX, 500);
  assert.equal(logMax(true), HISTORY_MAX);
  assert.ok(HISTORY_MAX > LIVE_MAX);
});
