/*
 * The pure logic of the controller's settings sections (docs/plans/shared-controller-settings.md), shared by the card
 * (piscine-card.js imports it, the release bundles it) and the controller's page (webui/settings-model.js links here):
 * passwords and the screen's PIN, degrees, time zones, today's sunrise and sunset, probe offsets. No DOM, no device: unit-tested in
 * webui/test/setup-model.test.mjs.
 *
 * Time zones (docs/plans/secret-free-firmware.md): the controller applies a POSIX TZ string (Timezone) and only shows
 * the IANA name beside it (Timezone Name), so whoever sets one writes both. Browsers know IANA names but not their
 * POSIX rules, hence:
 *   - posixOf(), the one IANA -> POSIX conversion: the card's full table (PiscineCard.posixTz, generated from tzdata
 *     by tools/tz-posix.py); the list below only when the card isn't defined (unit tests);
 *   - TIMEZONES, the zones a pool owner here is likely to be in, with the rule in force (each zone file's footer
 *     line, tzdata 2025): the position form's dropdown. A zone posixOf() doesn't know is typed as a POSIX string,
 *     with its name.
 */

const CET = "CET-1CEST,M3.5.0,M10.5.0/3";
const EET = "EET-2EEST,M3.5.0/3,M10.5.0/4";
const WET = "WET0WEST,M3.5.0/1,M10.5.0";
const US = ",M3.2.0,M11.1.0";

/** The dropdown's zones: [IANA name, POSIX TZ], sorted by name. */
export const TIMEZONES = [
  ["Africa/Abidjan", "GMT0"],
  ["Africa/Algiers", "CET-1"],
  ["Africa/Tunis", "CET-1"],
  ["America/Cayenne", "<-03>3"],
  ["America/Chicago", `CST6CDT${US}`],
  ["America/Denver", `MST7MDT${US}`],
  ["America/Guadeloupe", "AST4"],
  ["America/Los_Angeles", `PST8PDT${US}`],
  ["America/Martinique", "AST4"],
  ["America/Miquelon", `<-03>3<-02>${US}`],
  ["America/New_York", `EST5EDT${US}`],
  ["America/Phoenix", "MST7"],
  ["America/Toronto", `EST5EDT${US}`],
  ["Asia/Dubai", "<+04>-4"],
  ["Asia/Kolkata", "IST-5:30"],
  ["Atlantic/Canary", WET],
  ["Atlantic/Madeira", WET],
  ["Australia/Perth", "AWST-8"],
  ["Australia/Sydney", "AEST-10AEDT,M10.1.0,M4.1.0/3"],
  ["Europe/Amsterdam", CET],
  ["Europe/Andorra", CET],
  ["Europe/Athens", EET],
  ["Europe/Berlin", CET],
  ["Europe/Brussels", CET],
  ["Europe/Bucharest", EET],
  ["Europe/Budapest", CET],
  ["Europe/Copenhagen", CET],
  ["Europe/Dublin", "GMT0IST,M3.5.0/1,M10.5.0"],
  ["Europe/Helsinki", EET],
  ["Europe/Lisbon", WET],
  ["Europe/London", "GMT0BST,M3.5.0/1,M10.5.0"],
  ["Europe/Luxembourg", CET],
  ["Europe/Madrid", CET],
  ["Europe/Monaco", CET],
  ["Europe/Oslo", CET],
  ["Europe/Paris", CET],
  ["Europe/Prague", CET],
  ["Europe/Rome", CET],
  ["Europe/Stockholm", CET],
  ["Europe/Vienna", CET],
  ["Europe/Warsaw", CET],
  ["Europe/Zurich", CET],
  ["Indian/Mayotte", "EAT-3"],
  ["Indian/Reunion", "<+04>-4"],
  ["Pacific/Noumea", "<+11>-11"],
  ["Pacific/Tahiti", "<-10>10"],
  ["Pacific/Wallis", "<+12>-12"],
  ["UTC", "UTC0"],
];

/** The POSIX string of an IANA name, or null when unknown. The page's only conversion: see the header. */
export const posixOf = (name) =>
  globalThis.customElements?.get("piscine-card")?.posixTz?.(name) ?? TIMEZONES.find(([iana]) => iana === name)?.[1] ?? null;

/** A POSIX TZ string as the controller's parser takes it: std offset [dst [offset] [,rule,rule]]. */
const NAME = "(?:<[+-]?[A-Za-z0-9]+>|[A-Za-z]{3,})";
const OFFSET = "[+-]?\\d{1,2}(?::\\d{2}){0,2}";
const RULE = "(?:M\\d{1,2}\\.[1-5]\\.[0-6]|J?\\d{1,3})(?:\\/[+-]?\\d{1,3}(?::\\d{2}){0,2})?";
const POSIX_RE = new RegExp(`^${NAME}${OFFSET}(?:${NAME}(?:${OFFSET})?(?:,${RULE},${RULE})?)?$`);
export const validPosix = (text) => String(text).length <= 64 && POSIX_RE.test(String(text));

/** What the controller's Timezone Name takes (valid_zone_name in device_settings.h). */
export const validZoneName = (text) => /^[A-Za-z0-9/_+-]{1,64}$/.test(String(text));

/** This browser's IANA zone ("" when it won't say). */
export function browserZone() {
  try {
    return Intl.DateTimeFormat().resolvedOptions().timeZone || "";
  } catch {
    return "";
  }
}

/** A POSIX string's standard offset east of UTC, in minutes ("CET-1…" -> 60: POSIX counts west as positive). */
export function posixStandardOffset(posix) {
  const m = new RegExp(`^${NAME}([+-]?)(\\d{1,2})(?::(\\d{2}))?`).exec(String(posix));
  if (!m) return 0;
  return (m[1] === "-" ? 1 : -1) * (Number(m[2]) * 60 + Number(m[3] || 0));
}

/**
 * "HH:MM" of `date` in a zone: by its IANA name when this browser knows it (summer time included),
 * else by the POSIX string's standard offset.
 */
export function clockIn(date, name, posix, locale = undefined) {
  const opts = { hour: "2-digit", minute: "2-digit" };
  if (name) {
    try {
      return date.toLocaleTimeString(locale, { ...opts, timeZone: name });
    } catch {
      // not a zone this browser knows: the POSIX offset below
    }
  }
  const shifted = new Date(date.getTime() + posixStandardOffset(posix) * 60000);
  return shifted.toLocaleTimeString(locale, { ...opts, timeZone: "UTC" });
}

/* ---------------------------------------------------------------- passwords, degrees, the sun, probe offsets */

/**
 * What's wrong with a new password and its confirmation (the firmware takes 8 to 64 characters), as a code (the page's
 * setup.pw.<code>): short, long, differ; or null.
 */
export function passwordProblem(password, confirmation) {
  if (password.length < 8) return "short";
  if (password.length > 64) return "long";
  if (password !== confirmation) return "differ";
  return null;
}

/**
 * What's wrong with a new screen PIN and its confirmation (the controller's Panel PIN takes exactly four ASCII digits),
 * as a code (the card's card.acc.pin_<code>): digits, differ; or null.
 */
export function pinProblem(pin, confirmation) {
  if (!/^[0-9]{4}$/.test(pin)) return "digits";
  if (pin !== confirmation) return "differ";
  return null;
}

/** Degrees typed with a comma or a point (in any language) -> rounded to 0.01° (as the controller keeps them), or null. */
export function parseDegrees(text) {
  const t = String(text ?? "").trim().replace(",", ".");
  if (!/^[+-]?\d+(\.\d*)?$|^[+-]?\.\d+$/.test(t)) return null;
  return Math.round(Number(t) * 100) / 100;
}

/** 43.3 -> "43,30" (`comma`: the language writes decimals with a comma) or "43.30" (an input's value), NaN -> "". */
export const degreesInput = (v, comma = true) => (Number.isFinite(v) ? (comma ? v.toFixed(2).replace(".", ",") : v.toFixed(2)) : "");

/**
 * Sunrise and sunset on `date`'s day (UTC), from NOAA's approximation: {rise, set} as Dates, or
 * {polar: "day" | "night"} when the sun doesn't rise or set. A minute or two off: a sanity check.
 */
export function sunTimes(lat, lon, date = new Date()) {
  const rad = Math.PI / 180;
  const midnight = Date.UTC(date.getUTCFullYear(), date.getUTCMonth(), date.getUTCDate());
  const dayOfYear = Math.round((midnight - Date.UTC(date.getUTCFullYear(), 0, 1)) / 864e5) + 1;
  const g = ((2 * Math.PI) / 365) * (dayOfYear - 1);
  const eqTime = 229.18 * (0.000075 + 0.001868 * Math.cos(g) - 0.032077 * Math.sin(g)
    - 0.014615 * Math.cos(2 * g) - 0.040849 * Math.sin(2 * g));
  const decl = 0.006918 - 0.399912 * Math.cos(g) + 0.070257 * Math.sin(g) - 0.006758 * Math.cos(2 * g)
    + 0.000907 * Math.sin(2 * g) - 0.002697 * Math.cos(3 * g) + 0.00148 * Math.sin(3 * g);
  const cosH = (Math.cos(90.833 * rad) - Math.sin(lat * rad) * Math.sin(decl)) / (Math.cos(lat * rad) * Math.cos(decl));
  if (cosH > 1) return { polar: "night" };
  if (cosH < -1) return { polar: "day" };
  const ha = Math.acos(cosH) / rad;
  const at = (minutes) => new Date(midnight + minutes * 60000);
  return { rise: at(720 - 4 * (lon + ha) - eqTime), set: at(720 - 4 * (lon - ha) - eqTime) };
}

/**
 * Whether a probe is being warmed in a hand (the way to tell probes apart): from its last readings, oldest first, "up"
 * while it climbs, "down" once it cools back, "" when it stays within 1 °C.
 */
export function probeTrend(readings) {
  const r = readings.filter(Number.isFinite);
  if (r.length < 2 || Math.max(...r) - Math.min(...r) < 1) return "";
  const last = r[r.length - 1], prev = r.slice(0, -1).reverse().find((v) => v !== last);
  return prev === undefined ? "" : last > prev ? "up" : "down";
}

/** Fill Alarm After's range and step (fill-meter.yaml), in minutes; 0 = no alarm. */
export const FILL_ALARM = { min: 0, max: 1440, step: 5 };

/**
 * « Alarme après » as typed ("60", " 1 440 ", "90 min") -> whole minutes within the range, rounded to its step (the
 * entity's min, max and step, FILL_ALARM's by default); null when it isn't a number or is out of range.
 */
export function parseAlarmMinutes(text, { min, max, step } = FILL_ALARM) {
  const t = String(text ?? "").replace(/\s|min$/gi, "");
  if (!/^\d+$/.test(t)) return null;
  const v = Number(t);
  return v < min || v > max ? null : Math.round(v / step) * step;
}

/** Pool/Pad/Outdoor Probe Offset's range and step (device-settings.yaml), in °C: the page's sliders. */
export const PROBE_OFFSET = { min: -5, max: 5, step: 0.1 };

/**
 * A probe offset moved by `steps` steps (− / +), kept to the tenth and within the range (the entity's min, max and step,
 * PROBE_OFFSET's by default); never « −0 ».
 */
export function nudgeOffset(value, steps, { min, max, step } = PROBE_OFFSET) {
  const v = Math.round(((Number(value) || 0) + steps * step) * 10) / 10;
  return Math.min(max, Math.max(min, v)) || 0;
}
