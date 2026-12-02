/**
 * Réglages contrôleur's sub-tabs (#reglages-controleur/<sub>): which one shows. The pure part of app.js's routing,
 * tested in webui/test/subtabs.test.mjs.
 */

/** The sub-tabs, in the bar's order. */
export const SUBS = ["general", "sondes", "securite", "systeme"];

/**
 * How long after the first states a sub-tab may still look empty because its states are on their way: the controller
 * sends them one by one over a few seconds, and a card stays hidden until its own are there.
 */
export const SUBS_SETTLE_MS = 5000;

/**
 * The sub-tabs the bar offers: those with something to show (`filled`), plus the one asked for (`want`) while the
 * states may still be coming in (`sinceMs` after the first ones), so a refresh doesn't leave it for another.
 */
export function offeredSubs(filled, want, sinceMs) {
  const waiting = sinceMs < SUBS_SETTLE_MS && SUBS.includes(want);
  return SUBS.filter((s) => filled.includes(s) || (waiting && s === want));
}

/**
 * The sub-tab to show: the one asked for, unless the bar doesn't offer it (a firmware without those entities); then
 * Général, or the first one offered. `offered` null: the controller has sent nothing yet, the one asked for shows.
 */
export function pickSub(want, offered) {
  if (!offered || !offered.length || offered.includes(want)) return want;
  return offered.includes("general") ? "general" : offered[0];
}
