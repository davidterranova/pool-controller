/*
 * Setting the controller up from its own page (docs/plans/secret-free-firmware.md, WP3): what used to
 * be compiled in from secrets.yaml lives on the controller now (device-settings.yaml).
 *
 *   - The setup wizard takes the page's place while Setup State isn't `configured`: page password →
 *     Wi-Fi → position and time zone → probes → Home Assistant, one step per missing item, opened at
 *     the first one. A step is done when Setup State no longer lists its item, so a page reopened
 *     after joining the home network, or after a factory reset, resumes where it should.
 *   - Steps 1, 3 and 4 draw piscine-card's sections in `mode: wizard` (the page password, the position, the probes'
 *     roles), the same as Réglages contrôleur's and Home Assistant's card (docs/plans/shared-controller-settings.md);
 *     the wizard keeps its flow: the steps, their words, « Continuer », step 2's Wi-Fi and step 5's key.
 *   - Réglages contrôleur › Sécurité › Home Assistant: the encryption key (paste, generate, forget). The tab's other
 *     sections are piscine-card's own (variant: controller, app.js).
 *   - A new Page Password ends every login session (docs/plans/page-login.md), this page's too: the page logs in
 *     again with it at once (login.js, through EspHass.textWriter: app.js), in the wizard as in Accès.
 *   - The fill meter (fill-meter.yaml) is optional, so not a Setup State item: the wizard's step 4 asks about it
 *     (« J'ai un compteur » runs its pulse test, « Pas de compteur » turns it off) without ever blocking a step.
 *   - On a controller with a touch panel (the S3 build, local-panel.yaml), finishing the wizard sets Panel Language to
 *     the page's language, so the screen speaks the language its owner set it up in.
 *   - A factory reset, from this page or Home Assistant, wipes the page password: Setup State asking for it again
 *     opens the wizard (if this page still reaches the controller).
 *
 * Every text is the page's language (page-i18n.js, keys setup.*): the HTML is rebuilt from t() at each render, and
 * paint() redraws what changed, so a change of language redraws in place and the wizard stays on its step.
 *
 * Secrets are write-only (CVE-2026-71260 leaks password-mode text values): a password or a key is
 * sent once, its form cleared, and the page never reads one back; whether each is set comes from
 * Setup State. app.js mounts this with its own helpers and calls the returned update on every change.
 */
import {
  SETUP_ITEMS, parseSetupState, nextStep, parseDetectedProbes, shortAddress,
  validApiKey, WAITING_FOR, FILL_DETECT, fillStatus, panelLangToSet,
} from "./setup-model.js";
import { t, fmt, andList, onLang, pageLang } from "./page-i18n.js";

/** The steps, in Setup State's order (SETUP_ITEMS): their short name (the step list) and title, setup.step.<item>. */
const stepName = (i) => t(`setup.step.${SETUP_ITEMS[i]}.name`);
const stepTitle = (i) => t(`setup.step.${SETUP_ITEMS[i]}.title`);
/** What the controller still needs, per Setup State item (« il lui faut … »): setup.need.<item>. */
const need = (item) => t(`setup.need.${item}`);
/** The probe roles: their select (E key) and name (the card's words). Bassin is the one the plan and freeze protection need. */
const ROLES = [
  { key: "poolProbe", label: "card.read.pool" },
  { key: "padProbe", label: "card.row.pad.label" },
  { key: "outdoorProbe", label: "card.read.outdoor" },
];
const NO_PROBE = "none";
const AP_SSID = "pool-controller";
const HOME_URL = "http://pool-controller.local";
/** How long a write may take to show in Setup State: the firmware republishes it right after each one. */
const CONFIRM_MS = 3000;

export function mountSetup({ hass, E, ui }) {
  const { icon, esc, toast, fmt1, bars } = ui;
  const $ = (id) => document.getElementById(id);
  const st = (id) => hass.states[id];
  const s = (id) => st(id)?.state;
  const n = (id) => parseFloat(s(id));
  /** A text entity's value, "" while unknown. */
  const text = (id) => (["unknown", "unavailable", undefined].includes(s(id)) ? "" : s(id));
  const refused = (e) => toast(t("page.refused", { error: e.message }), true);

  const wz = { open: false, step: 1, seen: false, afterReset: false, joinedFromHotspot: false };
  const view = { forget: false, paste: null, busy: false };
  let keyOrigin = null; // "paste" | "generated": how this page set the API key, for the wording only
  let lastMode = null, lastMissing = null;
  const joinHome = $("joinForm").parentNode; // step 2 borrows the Réglages contrôleur tab's network list and form

  /* ------------------------------------------------------------ device state */

  /** The missing items, in the wizard's order; null while the device hasn't said. */
  const missing = () => parseSetupState(s(E.setupState));
  const isMissing = (item) => !!missing()?.includes(item);
  const roleAddress = (key) => (text(E[key]) && s(E[key]) !== NO_PROBE ? s(E[key]) : null);
  const probes = () => parseDetectedProbes(s(E.detectedProbes));
  const linked = () => s(E.haLink) === "on";
  const deg = (v) => (Number.isFinite(v) ? `${fmt().number(v, { minimumFractionDigits: 2, maximumFractionDigits: 2, useGrouping: false })}°` : "—");
  /** The controller's « HH:MM » in the page's time format. */
  const hm = (v) => {
    const m = /^(\d{1,2}):(\d{2})$/.exec(String(v || ""));
    if (!m) return v;
    const d = new Date();
    d.setHours(+m[1], +m[2], 0, 0);
    return fmt().time(d);
  };
  /** Resolves true once `pred` holds, false after `ms`. */
  const until = (pred, ms) => new Promise((resolve) => {
    const end = Date.now() + ms;
    const poll = () => (pred() ? resolve(true) : Date.now() > end ? resolve(false) : setTimeout(poll, 200));
    poll();
  });
  /** Whether Setup State dropped `item` after a write: the device's own word that it took it. */
  const confirmed = (item) => until(() => !isMissing(item), CONFIRM_MS);

  /* ------------------------------------------------------------ HTML pieces */

  /** Set while a change of language redraws: what's typed in the forms is put back (paint). */
  let relabel = false;
  /** Sets a host's HTML only when it changed, so forms keep what's typed and selects stay open. */
  function paint(host, html) {
    if (host._html === html) return false;
    const typed = relabel ? [...host.querySelectorAll("form [name]")].map((el) => [el.form?.dataset.form, el.name, el.value]) : [];
    host.innerHTML = html;
    host._html = html;
    for (const [form, name, value] of typed) {
      const el = host.querySelector(`form[data-form="${form}"] [name="${name}"]`);
      if (el && el.value !== value) el.value = value;
    }
    return true;
  }
  const row = (ic, label, value, sub = "", cls = "") => `<div class="erow"><span class="ic">${icon(ic)}</span>
    <span class="name"><span>${label}</span>${sub ? `<small>${sub}</small>` : ""}</span><span class="val${cls ? ` ${cls}` : ""}">${value}</span></div>`;
  const hero = (cls, ic, title, sub) => `<div class="wz-hero ${cls}"><span class="ic">${icon(ic)}</span><span><b>${title}</b><small>${sub}</small></span></div>`;
  const lineBtn = (act, ic, label, extra = "") => `<button type="button" class="btn line" data-act="${act}"${extra}>${icon(ic)}<span>${label}</span></button>`;

  /* ------------------------------------------------------------ the steps' sections: piscine-card's */

  /**
   * Steps 1, 3 and 4 draw piscine-card's sections in `mode: wizard`: the page password's form, the position, the probes'
   * roles, the same as « Réglages contrôleur » and Home Assistant's card. Each element lives as long as the page, so
   * what is typed survives a repaint: a step's HTML has a placeholder ([data-sec]) the element moves into. « Continuer »
   * writes the password and the position (their save()); the wizard never reads their DOM, only their events.
   */
  const STEP_SECTION = { 1: "access", 3: "position", 4: "probes" };
  const sections = {};
  /** Each section's form, valid or not, as it last said (piscine-section-change); unknown until it is edited. */
  const valid = {};
  for (const section of Object.values(STEP_SECTION)) {
    const el = document.createElement("piscine-card");
    el.setConfig({ variant: "controller", section, mode: "wizard", icons: ui.icons, entities: ui.entities });
    sections[section] = el;
  }
  const isSection = (el) => Object.values(sections).includes(el);
  const slot = (section) => `<div class="wz-sec" data-sec="${section}"></div>`;
  /** Each step's section into its placeholder, fed while the wizard is open. */
  function placeSections() {
    for (const host of $("wzBody").querySelectorAll("[data-sec]")) {
      const el = sections[host.dataset.sec];
      if (el.parentNode !== host) host.appendChild(el);
    }
    if (wz.open) for (const el of Object.values(sections)) el.hass = hass;
  }

  /* ------------------------------------------------------------ the fill meter (fill-meter.yaml) */

  const hasFill = () => !!st(E.fillEnabled);
  const fillOn = () => s(E.fillEnabled) === "on";
  const { litres, minutes } = FILL_DETECT;
  /** Fill Meter Status in words: {cls, tag, sub}; a status this page doesn't know shows « ? ». */
  const fillWords = (status) => {
    const f = fillStatus(status);
    return f ? { cls: f.cls, tag: t(`setup.fill.status.${f.code}.tag`), sub: t(`setup.fill.status.${f.code}.sub`, { litres, minutes }) }
      : { cls: "idle", tag: "?", sub: "" };
  };
  async function setFill(on) {
    try {
      await hass.callService("switch", on ? "turn_on" : "turn_off", { entity_id: E.fillEnabled });
    } catch (e) {
      refused(e);
      return false;
    }
    toast(t(on ? "setup.fill.on_toast" : "setup.fill.off_toast"));
    return true;
  }
  async function fillTest() {
    try {
      await hass.press(E.fillDetect);
    } catch (e) {
      refused(e);
      return;
    }
    toast(t("setup.fill.listening_toast", { litres, minutes }));
  }
  /** The wizard's step 4, after the probes: optional, it never blocks « Continuer ». */
  function fillWizard() {
    const on = fillOn(), status = s(E.fillStatus), f = fillWords(status);
    const state = !on ? hero("idle", "water-off", t("setup.fill.wz_none"), t("setup.fill.wz_none_sub"))
      : status === "detected" ? hero("ok", "check", t("setup.fill.wz_detected"), t("setup.fill.wz_detected_sub"))
      : status === "listening" ? hero("idle", "water-sync", t("setup.fill.listening"), esc(f.sub))
      : status === "not_detected" ? hero("idle", "water-alert", t("setup.fill.wz_not_detected"), esc(f.sub))
      : "";
    return `<h3 class="wz-sub">${t("setup.fill.heading")} <small>${t("setup.fill.optional")}</small></h3>
      <p class="hint">${t("setup.fill.wz_intro")}</p>
      ${state}
      <div class="rowbtns">${lineBtn("fill-yes", "water-check", t(on && status === "detected" ? "setup.fill.retest" : "setup.fill.have"), status === "listening" ? " disabled" : "")}
        ${on ? lineBtn("fill-no", "water-off", t("setup.fill.have_not")) : ""}</div>`;
  }

  /* ------------------------------------------------------------ the API key: Home Assistant sets it */

  const haSteps = () => `<ol class="do"><li>${t("setup.ha.step1")}</li><li>${t("setup.ha.step2")}</li></ol>`;
  const haWait = () => `<div class="wz-wait">${hero("idle", "home-assistant", t("setup.ha.waiting"), t("setup.ha.waiting_sub"))}<div class="prog ind"><i></i></div></div>`;
  const openNote = () => `<p class="hint warnl">${t("setup.ha.open_note")}</p>`;
  const noHaLink = () => `<button type="button" class="linkbtn" data-act="key-skip"${view.busy ? " disabled" : ""}>${t("setup.ha.no_ha")}</button>`;
  function keyUI(ctx) {
    if (view.paste !== ctx) return `<div class="rowbtns">${lineBtn("key-paste", "key-variant", t("setup.ha.paste"), ` data-ctx="${ctx}"`)}</div>`;
    return `<form class="form" data-form="key" autocomplete="off"><label>${t("setup.ha.key_label")}<input name="key" class="mono" maxlength="44" spellcheck="false" autocapitalize="off" autocomplete="off" placeholder="…="></label>
      <p class="hint">${t("setup.ha.paste_hint")}</p>
      <div class="rowbtns"><button class="btn fill"${view.busy ? " disabled" : ""}>${t("setup.ha.save_key")}</button><button type="button" class="btn" data-act="key-cancel">${t("common.cancel")}</button></div></form>`;
  }
  /** The firmware validates a key, saves it, then refreshes Setup State: its `api_key` going says it took it. */
  async function keyChange(write, wanted, failure) {
    view.busy = true;
    render();
    try {
      await write();
      const ok = await until(() => isMissing("api_key") === !wanted, CONFIRM_MS);
      if (!ok) toast(t(failure), true);
      return ok;
    } catch (e) {
      refused(e);
      return false;
    } finally {
      view.busy = false;
      render();
    }
  }
  async function saveKey(form) {
    const key = form.elements.key.value.trim();
    if (!validApiKey(key)) return toast(t("setup.ha.key_invalid"), true);
    form.reset(); // sent once, never shown again
    if (!(await keyChange(() => hass.setText(E.apiKey, key), true, "setup.ha.key_refused"))) return;
    keyOrigin = "paste";
    view.paste = null;
    if (!wz.open) toast(t("setup.ha.key_saved"));
  }
  /** « Je n'utilise pas Home Assistant »: the controller draws a random key nobody sees, so its API is closed. */
  async function withoutHomeAssistant() {
    if (!(await keyChange(() => hass.press(E.generateKey), true, "setup.ha.key_gen_failed"))) return false;
    keyOrigin = "generated";
    view.paste = null;
    if (!wz.open) toast(t("setup.ha.key_generated"));
    return true;
  }
  /**
   * « Ajouter à Home Assistant » (not connected) or « Réinitialiser la clé » (connected): the controller forgets its key,
   * and Home Assistant sets one when it adds it (again).
   */
  async function forgetKey() {
    view.forget = false;
    if (!(await keyChange(() => hass.press(E.forgetKey), false, "setup.ha.forget_failed"))) return;
    keyOrigin = null;
    toast(t("setup.ha.forgotten"));
  }

  /* ------------------------------------------------------------ Réglages contrôleur tab sections */

  function haBody() {
    if (isMissing("api_key")) {
      return row("key-variant", t("setup.ha.key_row"), t("setup.ha.key_unset"), t("setup.ha.key_unset_sub"), "bad")
        + row("home-assistant", "Home Assistant", t("setup.ha.state_waiting"), t("setup.ha.state_waiting_sub"), "warn")
        + haSteps() + haWait() + openNote()
        + `<div class="${view.paste === "ctl" ? "inl" : "keyslot"}">${keyUI("ctl")}</div>${noHaLink()}`;
    }
    const by = t(keyOrigin === "paste" ? "setup.ha.by_paste" : keyOrigin === "generated" ? "setup.ha.by_generated"
      : linked() ? "setup.ha.by_ha" : "setup.ha.by_unknown");
    const [state, cls, sub] = linked() ? [t("setup.ha.state_linked"), "", t("setup.ha.state_linked_sub")]
      : keyOrigin === "generated" ? [t("setup.ha.state_unused"), "", t("setup.ha.state_unused_sub")]
      : [t("setup.ha.state_unlinked"), "warn", t("setup.ha.state_unlinked_sub")];
    let html = row("key-variant", t("setup.ha.key_row"), t("setup.ha.key_set"), by) + row("home-assistant", "Home Assistant", state, sub, cls);
    // Not connected: forgetting the key is how Home Assistant gets to add the controller. Connected: a reset (a new Home
    // Assistant, a key that leaked), which cuts Home Assistant off until it adds the controller again: said first.
    const on = linked();
    html += view.forget
      ? `<div class="inl"><p class="hint">${t(on ? "setup.ha.reset_hint" : "setup.ha.forget_hint")}</p>
        <div class="rowbtns"><button type="button" class="btn" data-act="ha-forget-no">${t("common.cancel")}</button><button type="button" class="btn fill${on ? " danger" : ""}" data-act="ha-forget-yes"${view.busy ? " disabled" : ""}>${t("setup.ha.forget")}</button></div></div>`
      : `<div class="rowbtns">${on ? lineBtn("ha-forget", "key-remove", t("setup.ha.reset")) : lineBtn("ha-forget", "home-assistant", t("setup.ha.add"))}</div>`;
    return html;
  }
  /** Réglages contrôleur › Home Assistant: the key, this page's own (Home Assistant's card only says whether it is set). */
  function renderSections() {
    $("haStack").hidden = !st(E.apiKey);
    if (st(E.apiKey)) paint($("haBody"), haBody());
  }

  /* ------------------------------------------------------------ the wizard */

  function openWizard(m) {
    Object.assign(wz, { open: true, step: nextStep(m), joinedFromHotspot: false,
      afterReset: m.includes("page_password") && !m.includes("position") && !m.includes("probes") });
    view.paste = null;
    scrollTo({ top: 0 });
  }
  function go(step) {
    if (wz.step === 5 && step !== 5) view.paste = null; // a pasted key never outlives its step
    wz.step = step;
    render();
    scrollTo({ top: 0 });
  }
  /** Joined the home network from the hotspot: the hotspot stops, so this page can't follow the controller. */
  const reconnecting = () => wz.joinedFromHotspot && (s(E.wifiMode) === "Connected" || !hass.connected);
  function placeJoin() {
    const here = wz.open && wz.step === 2 && !reconnecting() && s(E.wifiMode) !== "Connected";
    const target = here ? $("wzWifi") : joinHome;
    if ($("joinForm").parentNode !== target) target.append($("nets"), $("joinForm"));
    $("wzWifi").hidden = !here;
  }
  function stepBody(step, m) {
    if (step === 1) {
      return (wz.afterReset
        ? `<p class="wz-intro">${t("setup.wz1.after_reset", { needs: andList(m.map(need)) })}</p>`
        : `<p class="wz-intro">${t("setup.wz1.new")}</p>`)
        + `<p class="hint">${t("setup.wz1.hotspot", { ssid: AP_SSID })}</p>
        ${slot("access")}
        <p class="hint">${t("setup.wz1.hint")}</p>
        ${m.includes("page_password") ? "" : `<p class="hint okl">${t("setup.wz1.set")}</p>`}`;
    }
    if (step === 2) {
      const mode = s(E.wifiMode), ssid = esc(text(E.wifiSsid));
      if (reconnecting()) {
        const next = nextStep(m.filter((k) => k !== "wifi"));
        return (mode === "Connected"
          ? hero("ok", "check", t("page.wifi.connected_to", { ssid }), t("setup.wz2.hotspot_off"))
          : hero("idle", "wifi-sync", t("page.wifi.connecting_to", { ssid: esc(text(E.joinSsid)) }), t("setup.wz2.hotspot_will_stop")))
          + `<ol class="do"><li>${t("setup.wz2.reconnect", { ssid: ssid || esc(text(E.joinSsid)) })}</li><li>${t("setup.wz2.open", { url: `<b>${HOME_URL}</b>` })}${text(E.ip) ? ` (${t("setup.wz2.or")} http://${esc(text(E.ip))})` : ""}.</li>
            <li>${t("setup.wz2.resume", { step: next <= 5 ? `<b>${next} · ${stepName(next - 1)}</b>` : t("setup.wz2.none") })}</li></ol>`;
      }
      if (mode === "Connected") {
        return hero("ok", bars(n(E.wifiSignal)), t("page.wifi.connected_to", { ssid }), `${t("setup.wz2.signal", { dbm: n(E.wifiSignal) })} · ${esc(text(E.ip))}`)
          + `<p class="hint">${t("setup.wz2.change_later")}</p>`;
      }
      return (mode === "Connecting"
        ? hero("idle", "wifi-sync", t("page.wifi.connecting_to", { ssid: esc(text(E.joinSsid)) }), t("setup.wz2.connecting_sub"))
        : hero("idle", "access-point", t("page.wifi.hotspot_named", { ssid: AP_SSID }), t("setup.wz2.hotspot_sub")))
        + `<p class="wz-intro">${t("setup.wz2.intro")}</p>`
        + `<p class="hint">${t("setup.wz2.lose_link", { item: '<span class="mono">wifi</span>' })}</p>`;
    }
    if (step === 3) return `<p class="wz-intro">${t("setup.wz3.intro")}</p>${slot("position")}`;
    if (step === 4) {
      const k = probes().length;
      return (k ? `<p class="wz-intro">${t("setup.wz4.found", { count: k })}</p>` : "") + slot("probes")
        + (hasFill() ? fillWizard() : "");
    }
    if (step === 5) {
      const intro = `<p class="wz-intro">${t("setup.wz5.intro")}</p>`;
      if (m.includes("api_key")) {
        return intro + haSteps()
          + (s(E.wifiMode) && s(E.wifiMode) !== "Connected" ? `<p class="hint warnl">${t("setup.wz5.not_home")}</p>` : "")
          + (wz.afterReset ? `<p class="hint">${t("setup.wz5.after_reset")}</p>` : "")
          + haWait() + openNote()
          + `<p class="hint">${t("setup.wz5.otherwise")}</p><div class="keyslot">${keyUI("wz")}</div>${noHaLink()}`;
      }
      return intro + (keyOrigin === "paste" ? hero("ok", "check", t("setup.wz5.key_set"), t("setup.wz5.pasted"))
        : keyOrigin === "generated" ? hero("ok", "check", t("setup.wz5.without_ha"), t("setup.wz5.generated"))
        : linked() ? hero("ok", "check", t("setup.wz5.by_ha"), t("setup.wz5.by_ha_sub"))
        : hero("ok", "check", t("setup.wz5.key_set"), t("setup.wz5.unlinked")));
    }
    return doneBody();
  }
  function doneBody() {
    const w = text(E.waitingFor), real = (a, b) => text(a) && text(a) !== "--:--" && text(a) !== text(b);
    const blocks = `${hm(text(E.b1s))}–${hm(text(E.b1e))}`, blocks2 = `${hm(text(E.b2s))}–${hm(text(E.b2e))}`;
    const plan = w && w !== "--" ? t("setup.done.waits", { what: WAITING_FOR[w] ? t(WAITING_FOR[w]) : esc(w) })
      : real(E.b1s, E.b1e) ? (real(E.b2s, E.b2e) ? t("setup.done.plan2", { hours: fmt1(n(E.hoursPlanned)), block1: blocks, block2: blocks2 })
        : t("setup.done.plan1", { hours: fmt1(n(E.hoursPlanned)), block1: blocks }))
      : t("setup.done.plan");
    const role = (r) => (roleAddress(r.key) ? `${t(r.label)} ${shortAddress(roleAddress(r.key))}` : t("setup.done.role_none", { role: t(r.label) }));
    const zone = text(E.timezoneName) || t("card.pos.tz_posix");
    return hero("ok", "check", "Setup State : configured", plan) + "<div>"
      + row("lock", t("setup.acc.page"), t("setup.set"), t("setup.done.page_sub"))
      + row(bars(n(E.wifiSignal)), "Wi-Fi", esc(text(E.wifiSsid) || "—"), `${HOME_URL}${text(E.ip) ? ` · ${esc(text(E.ip))}` : ""}`)
      + row("map-marker-outline", t("card.sec.position"), `${deg(n(E.latitude))} · ${deg(n(E.longitude))}`, `${esc(zone)} · <span class="mono">${esc(text(E.timezone))}</span>`)
      + row("thermometer", t("card.sec.probes"), role(ROLES[0]), ROLES.slice(1).map(role).join(" · "))
      + row("home-assistant", "Home Assistant", t(linked() ? "setup.ha.state_linked" : keyOrigin === "generated" ? "setup.ha.state_unused" : "setup.done.key_set"),
        t(linked() ? "setup.done.ha_linked" : keyOrigin === "generated" ? "setup.done.ha_generated" : "setup.done.ha_where"))
      + "</div>";
  }
  function stepNav(step, m) {
    if (step === 6) return `<span class="sp"></span><button type="button" class="btn fill" data-act="wz-finish">${t("setup.nav.open")}</button>`;
    const blocked = view.busy || !hass.connected
      || (step === 1 && m.includes("page_password") && valid.access !== true)
      || (step === 2 && m.includes("wifi")) || (step === 3 && valid.position === false)
      || (step === 4 && !roleAddress("poolProbe")) || (step === 5 && m.includes("api_key"));
    const last = !m.some((item) => item !== SETUP_ITEMS[step - 1]);
    return `${step > 1 ? `<button type="button" class="btn line" data-act="wz-back">${t("setup.nav.back")}</button>` : ""}<span class="sp"></span>
      <button type="button" class="btn fill" data-act="wz-next"${blocked ? " disabled" : ""}>${t(last ? "setup.nav.finish" : "setup.nav.next")}</button>
      <button type="button" class="linkbtn later" data-act="wz-later">${t("setup.nav.later")}</button>`;
  }
  function renderWizard() {
    document.body.classList.toggle("setup", wz.open);
    $("wizard").hidden = !wz.open;
    placeJoin();
    if (!wz.open) return;
    const m = missing() || [], step = wz.step, left = m.length;
    paint($("wzSteps"), SETUP_ITEMS.map((item, i) => {
      const k = i + 1, label = stepName(i), cls = k === step ? "cur" : !m.includes(item) ? "done" : "";
      return `<li class="${cls}"><button type="button" class="n" ${cls === "done" ? `data-act="wz-goto" data-step="${k}"` : 'tabindex="-1"'}
        aria-label="${t(cls === "done" ? "setup.nav.step_done" : "setup.nav.step", { n: k, name: label })}"${k === step ? ' aria-current="step"' : ""}>${cls === "done" ? icon("check") : k}</button><span>${label}</span></li>`;
    }).join(""));
    paint($("wzState"), `Setup State : <span class="mono">${esc(s(E.setupState) || "…")}</span>`);
    $("wzTitle").textContent = step <= 5 ? `${step} · ${stepTitle(step - 1)}` : t("setup.nav.configured_title");
    const what = t(wz.afterReset ? "setup.nav.after_reset" : "setup.nav.first_install");
    const todo = !left ? "" : left > 1 ? t("setup.nav.todo", { count: left }) : m[0] === SETUP_ITEMS[step - 1] ? t("setup.nav.only_this") : t("setup.nav.todo", { count: 1 });
    $("wzSub").textContent = step <= 5
      ? `${what} · ${t("setup.nav.step_of", { n: step })}${todo ? ` · ${todo}` : ""}`
      : t(wz.afterReset ? "setup.nav.reinstall_done" : "setup.nav.install_done");
    const chip = $("wzChip");
    chip.className = `chip ${!hass.connected ? "bad" : step <= 5 ? "" : "ok"}`;
    chip.textContent = t(!hass.connected ? "page.conn.lost" : step <= 5 ? "setup.nav.not_configured" : "setup.nav.configured");
    paint($("wzBody"), stepBody(step, m));
    placeSections();
    paint($("wzNav"), stepNav(step, m));
  }
  async function wzNext() {
    if (view.busy) return;
    const step = wz.step;
    view.busy = true;
    render();
    try {
      if (step === 1) {
        const r = await sections.access.save(); // nothing typed: "same"
        if (r === null) return;
        if (r === "same" && isMissing("page_password")) return toast(t("setup.wz1.choose"), true);
      }
      if (step === 2 && isMissing("wifi")) return;
      if (step === 3 && !(await sections.position.save())) return;
      if (step === 4 && !roleAddress("poolProbe")) return toast(t("setup.wz4.need_pool"), true);
      if (step === 4 && !(await confirmed("probes"))) return toast(t("setup.wz4.not_confirmed"), true);
      if (step === 5 && isMissing("api_key")) return;
      wz.step = nextStep(missing() || [], step);
      if (wz.step === 6) panelLangToPage();
      scrollTo({ top: 0 });
    } finally {
      view.busy = false;
      render();
    }
  }
  /**
   * Finishing the wizard: a controller with a touch panel (Panel Language, the S3 build) shows the language its owner
   * set it up in. Written on reaching the last step and again on leaving it, as the language may change in between.
   */
  function panelLangToPage() {
    const lang = panelLangToSet(st(E.panelLang), pageLang());
    if (lang) hass.select(E.panelLang, lang).catch(refused);
  }
  /** Not configured, and the wizard closed (put off, or a key forgotten since): say so above the page. */
  function renderBanner() {
    const m = missing();
    paint($("setupAlerts"), !wz.open && m?.length
      ? `<div class="banner info">${icon("clipboard-check-outline")}<span>${t("setup.banner", { needs: andList(m.map(need)) })}</span>
        <button type="button" class="btn" data-act="wz-resume">${t("setup.banner_btn")}</button></div>`
      : "");
  }

  /* ------------------------------------------------------------ events */

  async function onClick(ev) {
    const b = ev.target.closest("[data-act]");
    if (!b || b.disabled) return;
    const inWizard = !!b.closest("#wizard"); // now: an await below may repaint the button away
    switch (b.dataset.act) {
      case "wz-next": return wzNext();
      case "wz-back": return go(wz.step - 1);
      case "wz-goto": return go(Number(b.dataset.step));
      case "wz-later":
        wz.open = false;
        break;
      case "wz-resume":
        openWizard(missing() || []);
        break;
      case "wz-finish":
        panelLangToPage();
        wz.open = false;
        location.hash = "#controle";
        toast(t("setup.nav.configured_toast"));
        break;
      case "key-paste": view.paste = b.dataset.ctx; break;
      case "key-cancel": view.paste = null; break;
      case "key-skip":
        if (await withoutHomeAssistant() && inWizard) {
          wz.step = nextStep(missing() || [], 5);
          scrollTo({ top: 0 });
        }
        break;
      case "ha-forget": view.forget = true; break;
      case "ha-forget-no": view.forget = false; break;
      case "ha-forget-yes": await forgetKey(); break;
      case "fill-yes": // the wizard: « J'ai un compteur » turns it on if needed, then tests it
        if (fillOn() || await setFill(true)) await fillTest();
        break;
      case "fill-no": await setFill(false); break;
      default: return;
    }
    render();
  }
  async function onSubmit(ev) {
    const form = ev.target.closest("form[data-form]");
    if (!form) return;
    ev.preventDefault();
    const kind = form.dataset.form;
    if (form.closest("#wizard") && kind !== "key") return wzNext();
    if (kind === "key") await saveKey(form);
    render();
  }
  document.addEventListener("click", onClick);
  document.addEventListener("submit", onSubmit);
  // The steps' sections: whether their form is ready (« Continuer »), and Enter in one, which runs it.
  document.addEventListener("piscine-section-change", (ev) => {
    if (!isSection(ev.target)) return;
    valid[ev.detail.section] = ev.detail.valid;
    render();
  });
  document.addEventListener("piscine-section-submit", (ev) => { if (isSection(ev.target) && wz.open) wzNext(); });

  /* ------------------------------------------------------------ every change */

  // A new language redraws everything in place: the wizard stays on its step, what's typed stays.
  onLang(() => {
    relabel = true;
    try { render(); } finally { relabel = false; }
  });
  function render() {
    renderWizard();
    renderSections();
    renderBanner();
  }
  return function update() {
    if (!st(E.setupState)) return; // a firmware from before the settings: nothing to set up here
    const m = missing();
    const mode = s(E.wifiMode);
    if (lastMode === "Hotspot" && mode === "Connecting") wz.joinedFromHotspot = true;
    if (lastMode === "Connecting" && mode === "Hotspot") wz.joinedFromHotspot = false; // the join failed
    lastMode = mode;
    if (m && !wz.seen) {
      wz.seen = true;
      if (m.length) openWizard(m);
    }
    // a factory reset (here or from Home Assistant) wiped the page password: the wizard asks for what it erased
    if (m && lastMissing && !lastMissing.includes("page_password") && m.includes("page_password") && !wz.open) openWizard(m);
    if (m) lastMissing = m;
    render();
  };
}
