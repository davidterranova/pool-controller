/*
 * The setup's logic, without the DOM or the device (setup.js draws from it): what Setup State and
 * Detected Probes say, which wizard step comes next, what the page checks before it writes a setting.
 * What the controller's settings sections check (passwords, degrees, time zones, the sun, probe offsets) is in
 * settings-model.js, shared with the card.
 */

/** Setup State's items, in the wizard's order: one item per step (step n = item n - 1). */
export const SETUP_ITEMS = ["page_password", "wifi", "position", "probes", "api_key"];

/**
 * Setup State ("configured", or the missing items: "page_password,wifi,…") -> the missing items in
 * the wizard's order ([] once configured), or null while the device hasn't said.
 */
export function parseSetupState(text) {
  const t = String(text ?? "").trim();
  if (!t || t === "unknown" || t === "unavailable") return null;
  if (t === "configured") return [];
  const listed = t.split(",").map((item) => item.trim());
  return SETUP_ITEMS.filter((item) => listed.includes(item));
}

/** The step (1-5) of the first missing item after step `after`, else from the start; 6 when none is missing. */
export function nextStep(missing, after = 0) {
  const steps = SETUP_ITEMS.map((item, i) => (missing.includes(item) ? i + 1 : 0)).filter(Boolean);
  return steps.find((n) => n > after) ?? steps[0] ?? 6;
}

/**
 * Detected Probes ("52000000518fe928: 13.6, ff00000026007028: --", or "--" for none) ->
 * [{address, celsius}], in the device's order; celsius is NaN for a probe that didn't answer.
 * The address is kept as the device wrote it: it is also the role selects' option.
 */
export function parseDetectedProbes(text) {
  return [...String(text ?? "").matchAll(/([0-9A-Fa-f]{16}): (-?\d+(?:\.\d+)?|--)/g)]
    .map((m) => ({ address: m[1], celsius: m[2] === "--" ? NaN : Number(m[2]) }));
}

/** "…e928": enough of an address to tell probes apart in a sentence. */
export const shortAddress = (address) => `…${String(address).slice(-4)}`;

/**
 * An API key as the firmware takes it (decode_api_key): base64 of 32 bytes, 44 characters ending in
 * one « = », not all zero.
 */
export function validApiKey(text) {
  if (!/^[A-Za-z0-9+/]{42}[AEIMQUYcgkosw048]=$/.test(String(text))) return false;
  return [...atob(text)].some((c) => c !== "\0");
}

/** Schedule Waiting For -> the key of what the plan waits for, in a sentence (« Le plan attend … »). */
export const WAITING_FOR = {
  position: "setup.waiting.position",
  timezone: "setup.waiting.timezone",
  clock: "setup.waiting.clock",
  "pool probe": "setup.waiting.pool_probe",
  "pool temperature": "setup.waiting.pool_temperature",
  "sunrise/sunset": "setup.waiting.sun",
};

/* ---------------------------------------------------------------- the fill meter (fill-meter.yaml) */

/** fill_meter.h's pulse test: this many litres within this many minutes. */
export const FILL_DETECT = { litres: 3, minutes: 5 };

/**
 * Fill Meter Status (off, untested, listening, detected, not_detected) -> how the page says it: {code (its words are
 * the page's setup.fill.status.<code>.tag and .sub, with FILL_DETECT's litres and minutes), cls (the tag's colour: ok,
 * warn, bad, idle)}; null for a word it doesn't know (a newer firmware's).
 */
export function fillStatus(status) {
  const cls = { off: "idle", untested: "idle", listening: "warn", detected: "ok", not_detected: "bad" }[String(status ?? "").trim()];
  return cls ? { code: String(status).trim(), cls } : null;
}



/**
 * Finishing the wizard on a controller with a touch panel (local-panel.yaml): the option Panel Language should take so
 * the screen speaks the page's language, or null when there is nothing to write (no panel, already that language, or a
 * language the panel doesn't offer). `panel` is the select's state ({state, attributes: {options}}), undefined without one.
 */
export function panelLangToSet(panel, lang) {
  if (!panel || panel.state === lang) return null;
  return (panel.attributes?.options || []).includes(lang) ? lang : null;
}
