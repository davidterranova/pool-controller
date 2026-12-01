# Shared controller settings: one implementation for the page and the card

Tracking document. One session per work package (WP). Planned on 2026-11-30 against `feat/controller-subtabs`
(PR #102, 1.19.0): « Controller settings » (« Réglages contrôleur ») in four sub-tabs, on the controller's page and in
the HA card's pop-up.

## Branches

The feature lives on **`feat/shared-controller-settings`**. It is branched from `feat/controller-subtabs`, because it
builds on #102's sub-tabs. Its draft PR targets main and says so. Once #102 merges, main is merged in and the PR
carries only this feature.

```
main ── feat/controller-subtabs (#102) ── feat/shared-controller-settings ──┬── …-s1-card-sections ──┐
                                                                            ├── …-s2-card-controls ──┤ PRs into the feature branch
                                                                            ├── …-s3-page-settings ──┤
                                                                            ├── …-s4-wizard ─────────┤
                                                                            └── …-s5-docs ───────────┘
                                                                            one PR into main = one release
```

To claim a WP:
1. Check `gh pr list --base feat/shared-controller-settings` and the table below.
2. Branch from `feat/shared-controller-settings` as `feat/shared-controller-settings-s<n>-<topic>`. In the first commit,
   set the WP's row to `in progress` with the branch name.
3. Open the PR into `feat/shared-controller-settings`, never into main. The PR that finishes the WP sets its row to
   `done` and links itself.
4. Each WP meets the full bar before it merges into the feature branch. That means:
   - the checks below are green;
   - every text exists in en, fr and es;
   - the screenshots below are taken;
   - the docs it touches are updated.

Rules of the feature branch:
- **Version:** card `VERSION` 1.20.0, the minor after #102's 1.19.0. If main releases 1.20.0 first, the next merge of
  main bumps it.
- **Keeping up:** merge main into the feature branch whenever it moves, and always before the final PR. Open WP branches
  then merge the feature branch in.
- **Mid-feature testing:**
  - the page: `make mock-webui`, and `MOCK_FRESH=1` for the wizard;
  - the card: `make card-preview`;
  - a real controller: `make ota` (Auto Update off on it, or it reinstalls the release over the development build).
- **Going live:** when every WP is `done` and every acceptance criterion is ticked, one PR from the feature branch into
  main. Its merge releases the version.

## Why

« Controller settings » is drawn twice:

- **On the controller's page:** by `webui/setup.js` (Position, Probes, Water meter, Access, Restart, Reset) and
  `webui/app.js` (Firmware, about 150 lines that copy the card's update logic).
- **In the HA card:** by `home-assistant/piscine-card.js`.

The setup wizard reuses `setup.js`'s Position, Probes, Water meter and password forms (steps 1, 3 and 4). Two
implementations drift apart. On 2026-11-30 the comparison found, for the same settings:

- different controls:
  - Yes/No buttons on the page, a switch in the card;
  - a row of buttons on the page, a list in the card;
  - a number box on the page, a slider in the card;
- different capabilities:
  - Position can be typed on the page; in the card it is read-only;
  - a password needs a confirmation on the page, not in the card;
  - offsets have − / + buttons on the page only.

The page already embeds the card for « Control » and for « Filtration and freeze protection » (`variant: settings`). This
feature does the same for the rest: one implementation, drawn by the card, embedded by the page and by its wizard.

## Decisions (2026-11-30)

1. **Scope: the settings and the wizard.** Firmware, Position, Probes, Water meter, Access (the passwords), Restart and
   Reset come from the card, in « Controller settings » and in the wizard's steps. Nothing of them stays in `setup.js`
   or `app.js`.
2. **Position: the card gains manual entry.**
   - The card's Position gets the page's form: latitude, longitude, the time zone list, and today's sunrise and sunset
     as a sanity check.
   - It keeps « Use Home Assistant's position and time zone », shown only where `hass.config` has a position, so not on
     the page.
3. **One control per kind of setting.** Where the two differ, the shared section takes the richer one:
   - the page's password form: new password, confirmation, show/hide;
   - the page's − / + beside each offset slider;
   - the card's number box for « Alarm after » (#102 already aligned it);
   - the card's switch for on/off (Fill Meter, Auto Update);
   - the card's list for the check interval;
   - the page's install steps under « Update » (requested, download, restart, installed) and its « updated » toast
     (moved into the card in S3, 2026-12-01; the percentage from Update Progress where the update entity has none);
   - the page's factory reset question, which lists what is erased and what is kept (S3).

   Review of the S2 PR may change a choice; the plan is then updated.
4. **Page-only, and staying so** (not the card's: they make no sense in Home Assistant, or would cut it off):
   - the encryption key's management (paste, generate, forget);
   - joining a Wi-Fi network;
   - the live log;
   - « Log out » of this browser;
   - the login screen;
   - the wizard's flow: steps, navigation, « Continue ».
5. **No firmware change.** The sections use entities that exist today.

## Contract

The shared sections are a new card variant. The page and its wizard embed one element per section, as they embed
`variant: settings` today.

```yaml
type: custom:piscine-card
variant: controller
section: firmware      # firmware | position | probes | meter | access | restart | reset
mode: settings         # settings (default) | wizard: the wizard's wording, no « Use Home Assistant's … », no heading
icons: {…}             # on the page: name -> SVG path (no <ha-icon> there)
entities: {…}          # the page's ids (E in esphome-hass.js, with firmware: E.fwUpdate), as for variant: settings
```

- **Its body:** each section draws the rows that the panel's « Controller settings » draws for it. The panel itself is
  rebuilt from the same section renderers, so the two can't drift.
- **Headings:** the host owns them (the page's `<h2>`, the panel's `.sp-h`). The variant draws rows only.
- **Events, for the wizard:**
  - `piscine-section-change`, `{section, valid}`: a form's content changed, or became valid or invalid (for example a
    position typed but not saved yet);
  - `piscine-section-saved`, `{section}`: a write the section made was accepted.

  - `piscine-section-submit`, `{section}`: Enter in a form in `mode: wizard`, for the wizard to run « Continue ». The
    wizard's forms have no submit button, so the card sends it on Enter itself (S4).

  The wizard enables « Continue » from Setup State and from these events. It never reads the section's DOM.
- **`save()`, for the wizard's « Continue »** (added in S2, 2026-12-01): the wizard writes the password and the
  position on « Continue », as today, so the element has a method for it. Position's and Access's form are checked and
  written as their own Save would, with the same toasts on a refusal. It resolves `"saved"`, `"same"` (nothing to
  write, or nothing typed) or `null` (refused; the section said why). Other sections write as they change and resolve
  `"same"`.
- **Page-only extras** go into a slot: `<div slot="extra">` under the section's rows. Used for the page's « Log out »
  under Access.
- **Hidden sections:** the element hides itself while the firmware has nothing for its section; the page hides the
  section's heading with it.
- **Services the sections call:**
  - `number.set_value`, `select.select_option`, `button.press`, `switch.turn_on` / `turn_off`, `update.install`;
  - `text.set_value`, which is new on the page: `EspHass.callService` maps it to the web server's text `set`. The
    passwords and the time zone need it. It goes through `EspHass.textWriter`, which the page replaces so that a new
    Page Password logs this page in again with it (`login.changePassword`).
- **Texts:** in the card's dictionaries (`home-assistant/i18n/`). The page's `setup.*` keys that only these sections use
  are removed. The check runs strict on both surfaces.
- **Icons:** every icon a section draws exists in `webui/icons.js`. A unit test lists the names the sections use and
  fails on a missing one.
- **Sun times:** `sunTimes` moves from `webui/setup-model.js` to a module both import. The time zone list
  (`webui/timezones.js`) does too. In the card bundle it adds about 5 kB.

## Acceptance criteria

- [x] **One implementation:**
  - `setup.js` and `app.js` draw none of Firmware, Position, Probes, Water meter, Access (passwords), Restart, Reset;
  - their former functions are gone (`posForm`, `probesHTML`, `offsetHTML`, `fillBody`, `fillAlarm`, `accBody`'s
    password lines, `restartBody`, `resetBody`, app.js's Firmware block).

  Verified by the S3 and S4 diffs, and by `grep` (2026-12-01: none of them, nor `pwForm`, `savePosition`,
  `savePassword`).
- [x] **Same rows and controls** on the page and in the card for those seven sections. Verified by screenshots side by
  side:
  - page at 1280 and 390 px, from `make mock-webui`;
  - card at 760 and 390 px, from `make card-preview`;
  - in en, fr and es.

  2026-12-01: 24 pairs, page | card, each sub-tab in each language and width, on the throwaway branch
  `shared-settings-s5-shots` (linked from the final PR). The card alone adds Home Assistant's rows: its own version,
  « Use Home Assistant's position », a version row that opens Home Assistant's dialog.
- [x] **The card's Position can be typed:** latitude, longitude and time zone, with the sunrise and sunset check, and
  still « Use Home Assistant's position ». Verified with a card-preview scenario and on HA.

  2026-12-01: in the preview (S2: a bad latitude refused, a listed zone and a POSIX one saved, « Nothing changed »).
  On HA: by the owner, 2026-12-01.
- [x] **The wizard works end to end** from a fresh controller (`make mock-webui MOCK_FRESH=1`):
  - password, Wi-Fi, position, probes and the water meter, then the key;
  - « Continue » enabled only when each step is done;
  - same result on a real controller after a factory reset.

  2026-12-01: on the fresh mock, headless, in fr and es at 390 px and en at 1280 px (S4). On a real controller: not
  run, by the owner's choice (2026-12-01): a factory reset erases the Wi-Fi and the key, so it needs someone at the
  hotspot and Home Assistant adding the controller again; the mock's run stands for it.
- [x] **Checks green** locally and in CI (2026-12-01: each, locally on S2, S3 and S4, and CI on #105, #106, #107):
  - `make i18n-check` (strict, so no unused page keys);
  - `make webui-test`;
  - `make card-preview-check`, source and bundle;
  - `make mock-ui-check`;
  - `make ha-dashboard-check`.
- [x] **Docs:** README, POOL-CONTROLLER.md, `home-assistant/dashboard/README.md` and the card's header comment describe
  the shared sections and the card's Position entry (S3's header comment, S5's docs, 2026-12-01).
- [x] **Verified on real targets:**
  - the page on the controller (`make ota`): each section, and the wizard after a factory reset;
  - the card in Home Assistant.

  2026-12-01, after the 1.20.0 release (Auto Update, then the owner's update in HACS):
  - the controller runs v1.20.0 (Firmware Version, 15:55), back online in Auto, Setup State `configured`, Update
    Status `up_to_date`;
  - it serves the 1.20.0 page: its bundle (`/0.js`) has the shared sections (`fwHost` … `resetHost`), `textWriter`,
    the wizard's `mode: "wizard"` and the install steps, and none of the old forms (`posBody`, `probesHTML`);
  - Home Assistant's Marketplace has the card at v1.20.0.

  Seen by the owner, logged in, 2026-12-01: each sub-tab on the page, and the card's « Controller settings » in Home
  Assistant, a Position typed included. The wizard after a factory reset was not run on the controller (see above).

  Date of each check recorded here. Decided 2026-12-01: after the release (1.20.0), as the card reaches Home
  Assistant only through one (HACS) and Auto Update brings the firmware; the dates go in a follow-up PR.

## Status

| WP | What | Depends on | Branch | Status | PR |
|---|---|---|---|---|---|
| S1 | Card: `variant: controller` with `section`; the panel's « Controller settings » built from the same renderers; preview scenarios per section | — | `feat/shared-controller-settings-s1-card-sections` | done | #104 |
| S2 | Card: the shared controls (Position typed with the sun check, password confirmation and show/hide, offset − / +); the `extra` slot; the wizard mode and events | S1 | `feat/shared-controller-settings-s2-card-controls` | done | #105 |
| S3 | Page: « Controller settings » embeds the sections; `text.set_value` in `EspHass`; app.js's Firmware and setup.js's settings copies removed; icons test | S1, S2 | `feat/shared-controller-settings-s3-page-settings` | done | #106 |
| S4 | Wizard: steps 1, 3 and 4 embed the sections in `mode: wizard`; setup.js's remaining copies and their page keys removed | S3 | `feat/shared-controller-settings-s4-wizard` | done | #107 |
| S5 | Docs pass, screenshots, verification on the controller and in HA | S1–S4 | `feat/shared-controller-settings-s5-docs` | done | #108 |

## Work packages

### S1: card sections

- **Scope:**
  - Split the panel's « Controller settings » renderers (`_updHtml`, `_renderPos`, `_renderRoles`, `_renderMeter`,
    `_renderAcc`, `_renderRestart`, `_renderReset`) into section units. Each takes a host element and the card's state.
  - The panel draws its sub-tabs from them.
  - `variant: controller` draws one, chosen by `section`.
- **Files:** `home-assistant/piscine-card.js`, `tools/card-preview/` (a scenario per section).
- **Done when:**
  - the panel looks the same as on #102 (`make card-shots` before and after);
  - each section renders alone in the preview;
  - checks green.

### S2: card controls

- **Scope:**
  - Position: latitude and longitude inputs, the time zone list, Save, the sunrise and sunset check, and « Use Home
    Assistant's … » when `hass.config` has a position.
  - Access: the password form with confirmation and show/hide.
  - Probes: − / + beside each offset slider.
  - `mode: wizard`: its wording, no Home Assistant button.
  - The `extra` slot, and the two events.
- **Files:** `home-assistant/piscine-card.js`, `home-assistant/i18n/*`, the shared sun and time-zone module,
  `tools/card-preview/`.
- **Done when:** the controls behave as the page's do today (same validation and toasts), in the preview, in three
  languages, at 390 and 760 px.

### S3: page settings

- **Scope:**
  - « Controller settings » embeds the sections in its sub-tabs; Wi-Fi, the log, the key and « Log out » stay the
    page's.
  - `EspHass.callService` maps `text.set_value`.
  - Remove app.js's Firmware block and setup.js's settings-only copies.
  - The icons test.
- **Files:** `webui/index.html`, `webui/app.js`, `webui/setup.js`, `webui/esphome-hass.js`, `webui/icons.js`,
  `webui/test/`, `webui/i18n-page/*`.
- **Done when:**
  - the page's four sub-tabs look and behave as the card's (screenshots);
  - `make mock-webui` shows no regression in each sub-tab;
  - checks green.

### S4: wizard

- **Scope:**
  - Step 1's password, step 3's position and step 4's probes and water meter embed the sections in `mode: wizard`.
  - « Continue » follows Setup State and the sections' events.
  - Remove setup.js's remaining copies and the page keys only they used.
- **Files:** `webui/setup.js`, `webui/setup-model.js`, `webui/test/`, `webui/i18n-page/*`.
- **Done when:** the wizard completes end to end in `make mock-webui MOCK_FRESH=1`, with the same validation as today;
  checks green.

### S5: docs and verification

- **Scope:**
  - The docs listed in the acceptance criteria.
  - Screenshots side by side, in the final PR.
  - The checks on the real controller and in HA, with their dates.

## Open questions

None at the start: the scope and Position were settled on 2026-11-30 (Decisions 1 and 2). Any that come up go here
with their date, and are answered before the WP that needs them merges.

- **The water meter in `mode: wizard`** (2026-12-01, S2): the wizard's step 4 asks « I have a meter » / « No meter »
  and runs the pulse test, with its own wording. S2 leaves the meter section as in settings; S4 decides whether the
  section gets that wording in `mode: wizard`, or the step keeps its two buttons over the shared rows. Answered in S4:
  the step keeps its question and two buttons, the wizard's flow (Decision 4), and embeds no meter section; the meter's
  rows are « Controller settings »'s.
- **A new page password on the page** (2026-12-01, S2): the card writes Page Password with `text.set_value`. On the
  page that ends the page's own session, so S3's `EspHass` routes that write through `login.changePassword`, as
  setup.js does today. Answered in S3: `EspHass.textWriter`, set by app.js.
- **After a factory reset** (2026-12-01, S3): setup.js reopened the wizard after its own reset button. The card's
  button doesn't tell the page, so setup.js now opens it when Setup State starts asking for the page password again,
  whoever reset the controller.
