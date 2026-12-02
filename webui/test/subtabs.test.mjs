// node --test webui/test/ (make webui-test): which of Réglages contrôleur's sub-tabs shows (subtabs.js).
import { test } from "node:test";
import assert from "node:assert/strict";
import { SUBS, SUBS_SETTLE_MS, offeredSubs, pickSub } from "../subtabs.js";

test("a refresh stays on the sub-tab asked for while the states come in, though only Système has drawn yet", () => {
  for (const want of SUBS) {
    const offered = offeredSubs(["systeme"], want, 200);
    assert.ok(offered.includes(want), want);
    assert.equal(pickSub(want, offered), want);
  }
  assert.deepEqual(offeredSubs(["systeme"], "securite", 200), ["securite", "systeme"], "in the bar's order");
});

test("once the states are in, a sub-tab with nothing leaves the bar and Général shows, else the first offered", () => {
  const late = SUBS_SETTLE_MS + 1;
  assert.deepEqual(offeredSubs(["general", "systeme"], "sondes", late), ["general", "systeme"]);
  assert.equal(pickSub("sondes", offeredSubs(["general", "systeme"], "sondes", late)), "general");
  assert.equal(pickSub("sondes", offeredSubs(["securite", "systeme"], "sondes", late)), "securite");
});

test("the sub-tab asked for comes back as soon as it has something", () => {
  assert.equal(pickSub("securite", ["general", "systeme"]), "general");
  assert.equal(pickSub("securite", ["general", "securite", "systeme"]), "securite");
});

test("before any state, or with nothing offered, the sub-tab asked for shows", () => {
  assert.equal(pickSub("securite", null), "securite");
  assert.equal(pickSub("securite", []), "securite");
});

test("an unknown sub-tab is never offered", () => {
  assert.deepEqual(offeredSubs([], "nope", 0), []);
});
