// The page reads each state message's entity id the way the controller's ESPHome sends it, and reloads itself when
// the controller comes back on another firmware.
import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { E, EspHass, STREAM_SILENT_MS, entityId, firmwareChanged, restartedSince, streamSilent } from "../esphome-hass.js";

test("ESPHome 2026.11: the id is « domain/Name »", () => {
  assert.equal(entityId({ id: "sensor/Pool Return Temperature", state: "13.2 °C" }), "sensor/Pool Return Temperature");
});

test("before 2026.11: name_id wins over the « domain-object_id » id", () => {
  assert.equal(entityId({ id: "select-manual_override", name_id: "select/Manual Override" }), "select/Manual Override");
});

test("an old-style id alone, or no id, is ignored", () => {
  assert.equal(entityId({ id: "sensor-wifi_signal" }), null);
  assert.equal(entityId({}), null);
});

test("a firmware update reloads the page, a reboot on the same firmware doesn't", () => {
  assert.equal(firmwareChanged(null, "v1.10.0"), false, "the first one seen, at load");
  assert.equal(firmwareChanged("v1.10.0", "v1.10.0"), false);
  assert.equal(firmwareChanged("v1.10.0", "v1.11.0"), true);
  assert.equal(firmwareChanged("v1.10.0", ""), false, "a firmware that doesn't say");
});

test("text.set_value (the card's passwords and time zone) posts the text's set, through the page's writer", async () => {
  globalThis.matchMedia ??= () => ({ matches: false, addEventListener() {} });
  const posted = [], fetch0 = globalThis.fetch;
  globalThis.fetch = async (url, opts) => (posted.push([opts.method, url]), { ok: true, status: 200 });
  try {
    const hass = new EspHass();
    await hass.callService("text", "set_value", { entity_id: "text/Timezone", value: "CET-1CEST,M3.5.0,M10.5.0/3" });
    assert.deepEqual(posted, [["POST", "/text/Timezone/set?value=CET-1CEST%2CM3.5.0%2CM10.5.0%2F3"]]);
    const seen = [];
    hass.textWriter = (id, value) => seen.push([id, value]);
    await hass.callService("text", "set_value", { entity_id: "text/Page Password", value: "s3cret-pw" });
    assert.deepEqual(seen, [["text/Page Password", "s3cret-pw"]]);
    assert.equal(posted.length, 1, "the page's writer posts it itself");
  } finally {
    globalThis.fetch = fetch0;
  }
});

test("every entity of the touch panel (local-panel.yaml) is one the page knows, so none lands in « Autres entités »", () => {
  const yaml = readFileSync(new URL("../../local-panel.yaml", import.meta.url), "utf8");
  const names = [...yaml.matchAll(/^\s*name: "([^"]+)"/gm)].map((m) => m[1]);
  assert.ok(names.length >= 6, "the panel's entities were found");
  const known = new Set(Object.values(E).map((id) => id.slice(id.indexOf("/") + 1)));
  for (const name of names) assert.ok(known.has(name), `${name} is in esphome-hass.js's E`);
});

test("a stream quiet for longer than three pings is dead, though still open", () => {
  assert.equal(streamSilent(0, STREAM_SILENT_MS), false, "10 s pings: three missed are still within it");
  assert.equal(streamSilent(0, STREAM_SILENT_MS + 1), true);
  assert.ok(STREAM_SILENT_MS > 30000, "more than three of ESPHome's 10 s pings");
});

test("a board that resets without closing the stream: the page opens a new one, then keeps the one that talks", (t) => {
  globalThis.matchMedia ??= () => ({ matches: false, addEventListener() {} });
  t.mock.timers.enable({ apis: ["setInterval", "setTimeout", "Date"] });
  const opened = [], ES0 = globalThis.EventSource, raf0 = globalThis.requestAnimationFrame;
  globalThis.requestAnimationFrame = () => 0;
  globalThis.EventSource = class {
    static CLOSED = 2;
    constructor() { this.on = {}; this.closed = false; opened.push(this); }
    addEventListener(type, fn) { (this.on[type] ||= []).push(fn); }
    emit(type, data = "{}") { for (const fn of this.on[type] || []) fn({ data }); }
    close() { this.closed = true; }
  };
  try {
    const hass = new EspHass();
    hass.connect();
    opened[0].emit("open");
    assert.equal(hass.connected, true);
    t.mock.timers.tick(30000);
    assert.equal(opened.length, 1, "30 s of silence: still trusted");
    t.mock.timers.tick(10000);
    assert.equal(opened.length, 2, "past 35 s: a new stream");
    assert.equal(opened[0].closed, true, "the dead one closed");
    assert.equal(hass.connected, false, "not connected until the new one opens");
    opened[1].emit("open");
    for (let i = 0; i < 6; i++) { t.mock.timers.tick(10000); opened[1].emit("ping"); }
    assert.equal(opened.length, 2, "a stream that pings is kept");
    hass.disconnect();
    t.mock.timers.tick(60000);
    assert.equal(opened.length, 2, "logged out: no watchdog left");
  } finally {
    globalThis.EventSource = ES0;
    globalThis.requestAnimationFrame = raf0;
  }
});

test("a restart that closes the stream: a new one as soon as the controller answers, not after its 30 s retry", async (t) => {
  globalThis.matchMedia ??= () => ({ matches: false, addEventListener() {} });
  t.mock.timers.enable({ apis: ["setInterval", "setTimeout", "Date"] });
  const opened = [], ES0 = globalThis.EventSource, raf0 = globalThis.requestAnimationFrame, fetch0 = globalThis.fetch;
  let answer = null; // /login/session: null = unreachable, else its status
  globalThis.fetch = async () => { if (answer === null) throw new Error("down"); return { ok: answer < 300, status: answer }; };
  globalThis.requestAnimationFrame = () => 0;
  globalThis.EventSource = class {
    static CLOSED = 2;
    constructor() { this.on = {}; this.closed = false; opened.push(this); }
    addEventListener(type, fn) { (this.on[type] ||= []).push(fn); }
    emit(type, data = "{}") { for (const fn of this.on[type] || []) fn({ data }); }
    close() { this.closed = true; }
  };
  const settle = () => new Promise((ok) => setImmediate(ok));
  try {
    const hass = new EspHass();
    hass.connect();
    opened[0].emit("open");
    t.mock.timers.tick(5000);
    opened[0].emit("error"); // Restart pressed: the controller closes the stream
    assert.equal(opened[0].closed, true, "closed here: the browser's own retry would wait 30 s");
    assert.equal(hass.connected, false);
    for (let i = 0; i < 4; i++) { await settle(); t.mock.timers.tick(2000); }
    assert.equal(opened.length, 1, "while it restarts, nothing to open");
    answer = 204; // back
    for (let i = 0; i < 2; i++) { await settle(); t.mock.timers.tick(2000); }
    assert.equal(opened.length, 2, "back: a new stream within 2 s");
    opened[1].emit("open");
    t.mock.timers.tick(5000);
    answer = 401;
    opened[1].emit("error"); // the session ended
    for (let i = 0; i < 5; i++) { await settle(); t.mock.timers.tick(2000); }
    assert.equal(opened.length, 2, "a login wanted: no new stream, the login screen connects again");
    hass.disconnect();
  } finally {
    globalThis.EventSource = ES0;
    globalThis.requestAnimationFrame = raf0;
    globalThis.fetch = fetch0;
  }
});

test("restartedSince: a controller younger than it would be had it kept running restarted", () => {
  const at = 1_000_000;
  assert.equal(restartedSince(3600, at, 12, at + 30_000), true, "rebooted: 12 s old, 30 s after it was an hour old");
  assert.equal(restartedSince(3600, at, 3630, at + 30_000), false, "a reconnect: it kept running");
  assert.equal(restartedSince(3600, at, 3627, at + 30_000), false, "whole seconds, read a little late");
  assert.equal(restartedSince(10, at, 4, at + 30_000), true, "restarted soon after a restart");
  assert.equal(restartedSince(NaN, 0, 12, at), false, "no reading before");
  assert.equal(restartedSince(0, 0, 12, at), false, "no reading before (uptime still null)");
});
