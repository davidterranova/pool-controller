// The page reads each state message's entity id the way the controller's ESPHome sends it, and reloads itself when
// the controller comes back on another firmware.
import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { E, EspHass, entityId, firmwareChanged } from "../esphome-hass.js";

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
