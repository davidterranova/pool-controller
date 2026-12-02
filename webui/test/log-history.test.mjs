// The log history's pure parts: reading /log/history, stamping its lines, merging it with the live log, the dividers.
import { test } from "node:test";
import assert from "node:assert/strict";
import {
  parseLine, parseHistory, stampEntries, fromHistory, fromLive, mergeHistory, dividers, normalise, logMax, LIVE_MAX,
  HISTORY_MAX, RENDER_MAX,
} from "../log-history.js";

const merge = (logs, liveStart, fetched, knownBoot) => mergeHistory(logs, liveStart, fetched, knownBoot).lines;
const GREEN = (s) => `\x1b[0;32m${s}\x1b[0m`;
const entry = (seq, up, line, utc = null, boot = 1, lvl = 3) => ({ seq, boot, up, utc, lvl, line });
const hist = (seq, up, line, boot = 1, t = 0) => fromHistory(entry(seq, up, line, null, boot), t);
const live = (up, line, t = 0) => fromLive(line, String(up), t);
const texts = (lines) => lines.map((l) => l.msg);

test("a line as ESPHome writes it: level, tag and message, colours dropped", () => {
  assert.deepEqual(parseLine(GREEN("[I][wifi:123]: Connected")), { level: "info", tag: "wifi:123", msg: "Connected" });
  assert.deepEqual(parseLine("\x1b[1;31m[E][ds18b20:9]: bad CRC\x1b[0m"), { level: "error", tag: "ds18b20:9", msg: "bad CRC" });
  assert.deepEqual(parseLine("no header at all"), { level: "info", tag: "", msg: "no header at all" });
});

test("the history body is read line by line, oldest first, a damaged line skipped", () => {
  const body =
    `{"seq":1,"boot":4,"up":1000,"utc":1767225600,"lvl":3,"line":"a"}\n` +
    `{"seq":2,"boot":4,"up":1500,"utc":null,"lvl":1,"line":"b \\"q\\" \\u001b[0m"}\n` +
    `not json\n` +
    `{"seq":3,"boot":4,"up":"x","utc":null,"lvl":3,"line":"bad up"}\n` +
    `{"seq":4,"boot":4,"up":2000,"utc":null,"lvl":3,"line":"cut sho`; // a response cut short
  assert.deepEqual(parseHistory(body), [
    { seq: 1, boot: 4, up: 1000, utc: 1767225600, lvl: 3, line: "a" },
    { seq: 2, boot: 4, up: 1500, utc: null, lvl: 1, line: 'b "q" \x1b[0m' },
  ]);
  assert.deepEqual(parseHistory(""), []);
  assert.equal(parseHistory(`{"seq":1,"up":5,"utc":null,"lvl":3,"line":"no boot field"}\n`)[0].boot, 0);
});

test("a line's time: its own UTC, else counted from the nearest line of its boot that has one", () => {
  const utc = 1767225600; // seconds
  const e = [entry(1, 1000, "a"), entry(2, 2000, "b"), entry(3, 10000, "c", utc), entry(4, 12000, "d"), entry(5, 13500, "e")];
  const t = stampEntries(e, { nowMs: 0, uptimeMs: 0 });
  assert.equal(t[2], utc * 1000);
  assert.equal(t[3], utc * 1000 + 2000, "after it, forward by the uptimes");
  assert.equal(t[4], utc * 1000 + 3500);
  assert.equal(t[1], utc * 1000 - 8000, "before the clock was set, back from the first one that has it");
  assert.equal(t[0], utc * 1000 - 9000);
});

test("uptimes of two boots are never compared: each boot is dated by its own lines", () => {
  const u1 = 1767225600, u2 = u1 + 7200;
  const e = [
    entry(1, 500, "boot 1, before its clock", null, 1), entry(2, 9000, "boot 1", u1, 1),
    entry(3, 400, "boot 2, before its clock", null, 2), entry(4, 8000, "boot 2", u2, 2), entry(5, 9000, "boot 2", null, 2),
  ];
  const t = stampEntries(e, { nowMs: 0, uptimeMs: 0 });
  assert.equal(t[0], u1 * 1000 - 8500);
  assert.equal(t[2], u2 * 1000 - 7600);
  assert.equal(t[4], u2 * 1000 + 1000);
});

test("a controller whose clock was never set: the running boot is counted back from its uptime now", () => {
  const e = [entry(1, 1000, "a", null, 3), entry(2, 4000, "b", null, 3)];
  const t = stampEntries(e, { nowMs: 1_000_000, uptimeMs: 10_000 });
  assert.deepEqual(t, [1_000_000 - 9000, 1_000_000 - 6000]);
});

test("an earlier boot with no UTC time anywhere has no time: it is not made up", () => {
  const e = [entry(1, 1000, "old boot", null, 2), entry(2, 4000, "old boot", null, 2), entry(3, 500, "running", null, 3)];
  const t = stampEntries(e, { nowMs: 1_000_000, uptimeMs: 10_000 });
  assert.deepEqual(t.slice(0, 2), [null, null]);
  assert.equal(t[2], 1_000_000 - 9500);
});

test("stamping survives the uptime counter's 49-day wrap", () => {
  const utc = 1767225600;
  const e = [entry(1, 0xfffffe00, "before the wrap"), entry(2, 0x00000200, "after it", utc)];
  const t = stampEntries(e, { nowMs: 0, uptimeMs: 0 });
  assert.equal(t[0], utc * 1000 - 0x400);
});

test("a history line and a live one are the same shape, told apart by `live`", () => {
  const h = hist(5, 100, GREEN("[I][a:1]: x"), 3, 42);
  assert.deepEqual({ ...h }, { level: "info", tag: "a:1", msg: "x", t: 42, up: 100, seq: 5, boot: 3, raw: GREEN("[I][a:1]: x"), live: false });
  const l = fromLive(GREEN("[I][a:1]: x"), "100", 43);
  assert.equal(l.live, true);
  assert.equal(l.up, 100);
  assert.equal(l.seq, null);
  assert.equal(l.boot, null, "its boot is learnt when a history arrives");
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
  const r = mergeHistory(held, 0, fetched, null);
  assert.deepEqual(texts(r.lines), ["one", "two", "three", "four"]);
  assert.deepEqual(r.lines.map((l) => l.live), [false, false, false, true], "the duplicate is the history's; the live one only is new");
  assert.equal(r.boot, 1);
  assert.equal(r.lines[3].boot, 1, "the stream's lines are of the running boot");
});

test("a reconnect: lines held from the earlier stream stay, what came in the gap is added once", () => {
  // The page held the history 1-2, then the stream delivered 3 and 4; it dropped; 5 and 6 were logged meanwhile.
  const held = [hist(1, 1000, "[I][a:1]: one"), hist(2, 2000, "[I][a:1]: two"), { ...live(3000, "[I][a:1]: three"), boot: 1 }, { ...live(4000, "[I][a:1]: four"), boot: 1 }];
  const fetched = [ // GET ?after=2
    hist(3, 3000, "[I][a:1]: three"),
    hist(4, 4000, "[I][a:1]: four"),
    hist(5, 5000, "[I][a:1]: five"),
    hist(6, 6000, "[I][a:1]: six"),
  ];
  // The new stream opened after 4 lines; one has arrived live (6), the fetch also has it.
  const stream = [live(6000, "[I][a:1]: six")];
  const merged = merge([...held, ...stream], held.length, fetched, 1);
  assert.deepEqual(texts(merged), ["one", "two", "three", "four", "five", "six"]);
  assert.deepEqual(merged.map((l) => l.live), [false, false, true, true, false, false]);
});

test("a reconnect: the lines the earlier stream delivered after its history (no boot known yet) are matched too", () => {
  const held = [hist(1, 1000, "[I][a:1]: one"), live(3000, "[I][a:1]: three"), live(4000, "[I][a:1]: four")];
  const r = mergeHistory(held, held.length, [hist(2, 3000, "[I][a:1]: three"), hist(3, 4000, "[I][a:1]: four"), hist(4, 5000, "[I][a:1]: five")], 1);
  assert.deepEqual(texts(r.lines), ["one", "three", "four", "five"]);
  assert.deepEqual(r.lines.map((l) => l.boot), [1, 1, 1, 1]);
});

test("a restart: the new boot's lines are never matched with the old boot's, whose uptimes they may equal", () => {
  // Boot 1's live lines are held; the controller restarted and logs the same boot sequence at the same uptimes.
  const old = [{ ...live(3000, "[I][wifi:1]: connected"), boot: 1 }, { ...live(4000, "[I][api:1]: HA connected"), boot: 1 }];
  const fetched = [ // GET ?after=<boot 1's last>: the whole of boot 2
    hist(10, 3001, "[I][wifi:1]: connected", 2),
    hist(11, 4000, "[I][api:1]: HA connected", 2),
  ];
  const r = mergeHistory(old, old.length, fetched, 1);
  assert.deepEqual(texts(r.lines), ["connected", "HA connected", "connected", "HA connected"]);
  assert.deepEqual(r.lines.map((l) => l.boot), [1, 1, 2, 2]);
  assert.equal(r.boot, 2);
});

test("a message the controller repeats is kept as many times as it came", () => {
  const same = "[I][wifi:1]: signal -60 dBm";
  const held = [live(3000, same)];
  const fetched = [hist(1, 1000, same), hist(2, 2000, same), hist(3, 3000, same)];
  const merged = merge(held, 0, fetched, null);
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
  const r = mergeHistory(held, 1, [hist(2, 2000, "[I][a:1]: two"), hist(3, 3000, "[I][a:1]: three")], 1);
  assert.deepEqual(texts(r.lines), ["one", "two", "three", "five"]);
  assert.equal(r.liveStart, 3);
  assert.equal(r.lines[r.liveStart].msg, "five");
});

test("nothing fetched: the page's lines are as they were, and the boot it knew stays", () => {
  const held = [live(1, "[I][a:1]: x")];
  assert.deepEqual(merge(held, 0, [], null), held);
  const r = mergeHistory(held, 0, [], 4);
  assert.equal(r.boot, 4);
  assert.equal(r.lines[0].boot, 4, "its live lines are of the boot it knew");
  assert.equal(mergeHistory(held, 0, [], null).liveStart, 0);
  assert.deepEqual(texts(merge([], 0, [hist(1, 1, "[I][a:1]: y")])), ["y"]);
});

test("dividers: « restart » where the boot changes, « earlier » before the first live line after a history", () => {
  const h = (s, boot) => hist(1, 1, `[I][a:1]: ${s}`, boot);
  const l = (s, boot = 2) => ({ ...live(2, `[I][a:1]: ${s}`), boot });
  assert.deepEqual(dividers([h("a", 1), h("b", 1), h("c", 2), l("d"), l("e")]), [
    { index: 2, kind: "restart" },
    { index: 3, kind: "earlier" },
  ]);
  assert.deepEqual(dividers([h("a", 1), h("b", 1), l("c", 1)]), [{ index: 2, kind: "earlier" }]);
  assert.deepEqual(dividers([l("c"), l("d")]), [], "no history: no divider");
  assert.deepEqual(dividers([h("a", 1), h("b", 1)]), [], "nothing live yet, no restart");
  assert.deepEqual(dividers([]), []);
  assert.deepEqual(dividers([h("a", 1), l("c", 1), h("x", 1), l("y", 1)]), [{ index: 1, kind: "earlier" }], "once");
  assert.deepEqual(dividers([h("a", 1), h("b", 2), h("c", 3)]).map((d) => d.index), [1, 2], "each restart");
  // Live lines whose boot isn't known yet (since the last history) don't make a restart.
  assert.deepEqual(dividers([h("a", 2), { ...live(2, "[I][a:1]: z"), boot: null }]), [{ index: 1, kind: "earlier" }]);
});

test("dividers: a filter keeps every restart, counted on the lines it hides too", () => {
  const h = (s, boot, lvl = "I") => hist(1, 1, `[${lvl}][a:1]: ${s}`, boot);
  const log = [h("a", 1, "W"), h("b", 1), h("c", 2), h("d", 3), h("e", 3, "W"), h("f", 4), h("g", 4, "W")];
  const warn = (l) => l.level === "warn";
  assert.deepEqual(dividers(log).filter((d) => d.kind === "restart").length, 3);
  assert.deepEqual(dividers(log, warn), [
    { index: 1, kind: "restart", count: 2 }, // boots 2 and 3 both started between « a » and « e »
    { index: 2, kind: "restart" },
  ]);
  assert.deepEqual(dividers([h("b", 1), h("c", 2, "W")], warn), [{ index: 0, kind: "restart" }], "above the first line shown");
  assert.deepEqual(dividers([h("a", 1, "W"), h("b", 1), h("c", 2)], warn), [{ index: 1, kind: "restart" }], "after the last line shown");
});

test("dividers: a line marked restart (a stream reopened on a younger controller) is one where the boots can't tell", () => {
  const l = (s, boot = null, restart = false) => ({ ...live(2, `[I][a:1]: ${s}`), boot, ...(restart ? { restart } : {}) });
  assert.deepEqual(dividers([l("a"), l("b"), l("c", null, true), l("d")]), [{ index: 2, kind: "restart" }], "no history");
  assert.deepEqual(dividers([l("a", 1), l("b", 1), l("c", null, true)]), [{ index: 2, kind: "restart" }], "its boot not known yet");
  assert.deepEqual(dividers([l("a", 1), l("b", 2, true)]), [{ index: 1, kind: "restart" }], "both known: once");
  assert.deepEqual(dividers([l("a", 1), l("b", 1, true)]), [], "the boots say it didn't restart");
  assert.deepEqual(dividers([l("a"), l("b")], undefined, true), [{ index: 2, kind: "restart" }], "pending: nothing logged since");
  assert.deepEqual(dividers([], undefined, true), [], "pending, nothing shown: nowhere to draw it");
});

test("the page keeps 500 lines as before, a day of history when it has one, and draws the newest", () => {
  assert.equal(logMax(false), LIVE_MAX);
  assert.equal(LIVE_MAX, 500);
  assert.equal(logMax(true), HISTORY_MAX);
  assert.ok(HISTORY_MAX > RENDER_MAX && RENDER_MAX > LIVE_MAX);
});
