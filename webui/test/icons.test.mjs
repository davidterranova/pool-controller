// node --test webui/test/ (make webui-test): every icon the page can draw is in its set (icons.js). The page has no
// icon font: a name missing there draws as nothing (or, in the card preview, as a dot).
import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync, readdirSync } from "node:fs";
import { ICONS } from "../icons.js";

const root = new URL("../../", import.meta.url);
const read = (path) => readFileSync(new URL(path, root), "utf8");
const missing = (names) => [...new Set(names)].filter((n) => !ICONS[n]).sort();

/**
 * Icons the YAML names that Material Design Icons doesn't have (so Home Assistant draws none either). Fixing them is
 * a firmware change; until then they are known here, and only here.
 */
const NOT_MDI = new Set([
  "calendar-weather", // Daily Outdoor History (pool-controller.yaml)
  "thermometer-refresh", // Update Temperature Sensors Now (pool-controller.yaml)
]);

test("the HA card's icons are in the page's set (the page draws the card with it)", () => {
  const card = read("home-assistant/piscine-card.js");
  const names = [
    ...card.matchAll(/_icon\("([a-z0-9-]+)"\)/g), // this._icon("download")
    ...[...card.matchAll(/_icon\([^)"]*\?([^)]*)\)/g)].flatMap((m) => [...m[1].matchAll(/"([a-z0-9-]+)"/g)]), // _icon(show ? "eye-off" : "eye")
    ...card.matchAll(/\bicon:\s*"([a-z0-9-]+)"/g), // { key, icon: "timer-check-outline" }
    ...card.matchAll(/\brow\("([a-z0-9-]+-[a-z0-9-]+|download|autorenew)",/g), // « Firmware »'s row(icon, label, …)
    ...card.matchAll(/\brow\("[a-zA-Z]+",\s*"([a-z0-9-]+)"/g), // « Position »'s row(key, icon, …)
  ].map((m) => m[1]);
  assert.ok(names.length > 30, "the patterns above still find the card's icons");
  assert.deepEqual(missing(names), []);
});

test("every entity icon of the firmware is in the page's set, but those Material Design Icons doesn't have", () => {
  const yaml = readdirSync(root).filter((f) => f.endsWith(".yaml")).map(read).join("\n");
  const names = [...yaml.matchAll(/icon:\s*"?mdi:([a-z0-9-]+)/g)].map((m) => m[1]).filter((n) => !NOT_MDI.has(n));
  assert.ok(names.length > 50, "the pattern above still finds the YAML's icons");
  assert.deepEqual(missing(names), []);
});
