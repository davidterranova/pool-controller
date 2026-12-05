# `ART-DESIGN` FT-001

| | |
|---|---|
| Item | `FT-001`, « Show the Position « Enregistrer » button only when the position changed » |
| Version | 2 (version 1 answered by `Q-06`, objections resolved here; version 2 answered by `Q-07`, no objection) |
| Status | `ready` |
| Based on | `ART-PRODUCT` version 1 (`ready`), [product.md](product.md) |
| Authoring role | Designer, Kandev task `7b3acd6e-f8c2-4974-8e53-f1083272bbac`, session `c914dfe4-d81e-469c-adfc-9de02b651731` |
| Date | 2026-12-05 |
| Class | `XS`: changed states only, in the combined refinement document (`FW-CPX-004`, `FW-CPX-010`) |

Revision read for the current interface: `main` at `712b71a`, `home-assistant/piscine-card.js` (`_wirePos`, `_posHints`, `_savePos`, `_renderPos`, `_posFromHa`) and `home-assistant/i18n/{en,fr,es}.json`. Texts are quoted in English with the French and the Spanish; the French is the source language of the owner, English the project's source in `i18n/en.json`.

## 1. What changes, in one paragraph

The Position form (`#posRows`, under the section title « Position ») keeps its fields, its hint lines and the Home Assistant row under it. Its **Save button** (« Save », « Enregistrer », « Guardar »; key `card.pos.save`), today always drawn at the form's bottom right, is drawn only while the form holds something the controller does not. Nothing else in the section changes: no text, no entity, no state code is added, edited or removed (`NG-5`, `NG-6`).

## 2. Definitions used by the states

- **Pending change** (`A-1`, `A-2`, `A-3`): the form's values (latitude, longitude, zone's POSIX string, zone's name) differ from the controller's, for at least one of them, by these rules:
  - **Degrees** are compared as the controller keeps them, to 0.01° (the form shows two decimals). Typing 45.764 over 45.76 is no change; 45.77 over 45.76 is one.
  - A degree field that holds text that is not a number or is out of range **differs** (`A-2`), except as the next rule says.
  - An **empty** degree field differs only when the controller holds a value for it. Empty over empty (a controller with no position, nothing typed) is no change by itself.
  - The preset zone of a controller with no zone differs (`A-3`).
  - **The controller is offline** (its entities are unavailable, so the form shows empty degrees and a preset zone that are not its values): the comparison is not made. The form has a pending change only if the owner has edited it since it was last filled. An untouched form offline has none.
- **Save button shown**: the button is in the form, after the last control, and in the tab order. **Save button absent**: the button is not drawn: not on screen, not in the tab order, not exposed to assistive technology.
- The button's presence follows the comparison at every moment (each keystroke, each change of a list, each new state from the controller, each redraw). It is never delayed, never animated, never kept « for a moment ». **Limit, as today:** while the owner's cursor is in a field of the form, a change made by another client does not refill the form; the comparison still runs, so the button is shown until the cursor leaves the form and the form refills (`SCN-09`, `SCN-10`).

## 3. Flows

| ID | Flow | Scenarios | Steps |
|---|---|---|---|
| `FLW-01` | The Position form shows « Save » only while there is something to save | `SCN-01`–`SCN-11`, `SCN-13`, `SCN-14` | 1. The owner opens « Controller settings » › « General » (« Réglages contrôleur » › « Général »; the tab is unchanged). 2. The section shows the form of the controller's position; no button. 3. The owner edits latitude, longitude or the time zone: the button appears at the first value that differs. 4. The owner puts the values back: the button disappears. 5. Or the owner presses the button: the card writes what changed, shows the toast, and the button disappears once the controller's values equal the form's. 6. Or the owner presses « Use » (the Home Assistant row): the controller takes Home Assistant's values, the form shows them and the button is absent |
| `FLW-02` | « Enter » in a field of the Position form | `SCN-12` | 1. The owner presses « Enter » in latitude, longitude, the zone's POSIX string or the zone's name. 2. With a pending change and the controller online, the form saves, as the button does. 3. With no pending change, nothing is written and the toast « Nothing changed » shows. 4. With the controller offline, nothing happens |

Coverage of `ART-PRODUCT` (`FW-REF-DESIGN-002`): each scenario is in one row above. `SCN-13` (the controller refuses the write) is the « not permitted » state of `FLW-01` below, unchanged. `SCN-14` (the wizard) is the wizard variant of `FLW-01` below, unchanged. Every flow cites at least one scenario.

## 4. States of `FLW-01` (changed states only)

The six states of `ART-DESIGN` (§2.7 of the workflow), each marked with what changes. « Same as today » means: the element, the text and the behaviour of `main` at `712b71a`.

### 4.1 Default: no pending change (`SCN-01`, `SCN-04`, `SCN-05`, `SCN-09`)

Elements in order, inside the « Position » section:
1. The two degree fields « Latitude » and « Longitude » (`card.pos.lat`, `card.pos.lon`), then the note under them (`card.pos.note`): same as today.
2. The time zone list, the two « POSIX » and « IANA » fields when « Other » is chosen, the zone hint line, the sunrise and sunset line: same as today.
3. **Changed: no button row under the form.** The last element of the form is the sunrise and sunset line.
4. The Home Assistant row (« Use Home Assistant's position and time zone » with its « Use » button) directly under the form, when Home Assistant has a position: same as today.

Distinguishes this state from `4.2`: no control named « Save » in the section. QA reads it from the section's controls (none is a button with that name) and from the screenshot (no button at the form's bottom right).

Interactions: typing in a field or changing the list is `4.2` as soon as a value differs. A new state from the controller, while the owner has typed nothing, refills the form and leaves this state (`SCN-09`). « Enter »: `FLW-02`.

### 4.2 Pending change: the button is shown (`SCN-02`, `SCN-03`, `SCN-06`, `SCN-08`, `SCN-10`, `SCN-11`)

Elements in order: those of `4.1`, then **the button row**: one button, right-aligned, labelled « Save » (`card.pos.save`: « Save » / « Enregistrer » / « Guardar »). The row and the button are the existing ones (`.fbtns`, `.btn`), with the same size and position as today.

Cases of this state:

| Case | The form holds | The section shows besides the button |
|---|---|---|
| Edited values | Valid values that differ from the controller's | The sunrise and sunset line with the new values (as today) |
| Restored values | Values equal to the controller's | Not this state: `4.1` (`SCN-03`) |
| Invalid zone | A POSIX string or a zone name that cannot be used | The zone hint line in red: « Invalid POSIX string. » (`card.pos.posix_invalid`) or « Invalid IANA name (Zone/City). » (`card.pos.iana_invalid`) (as today) |
| Invalid or empty degrees | A latitude or longitude that is not a number, is out of range, or is empty | The sunrise and sunset line returns to its introduction (`card.pos.sun_intro`, as today). **No red line is added for the degrees**: the reason is given when « Save » is pressed (`4.5`) |
| No position on the controller | Empty degrees, and the zone that Home Assistant or the browser gives, preset (`card.pos.preset_ha`, `card.pos.preset_browser`, as today) | The preset line (as today). The button is shown from the start (`A-3`, `SCN-08`) |

Distinguishes it from `4.1`: a button named « Save » (« Enregistrer », « Guardar ») at the form's bottom right. When the controller is online it is enabled; offline: `4.6`.

Interactions: pressing it, or « Enter » in a field (`FLW-02`), saves: `4.3`. Changing a value so that nothing differs: `4.1`.

### 4.3 In progress: saving (`SCN-05`)

Same as today while the write runs: the button carries the busy look (`.busy`) and does not take a second press as a second save; the form keeps the typed values. The button stays until the controller's values equal the form's (its echo can take a moment, longer for the zone's POSIX string). **Changed:** on that echo the button disappears; it is not kept, and not made inactive, after a save.

### 4.4 Success: saved (`SCN-04`, `SCN-05`)

- After « Save »: the toast « Position saved: today's plan recomputed » (« Position enregistrée : plan du jour recalculé », « Posición guardada: se ha recalculado el plan de hoy »; `card.pos.saved`), as today; then `4.1`. The form shows the saved values.
- After « Use » (`SCN-04`): the toast of today (`card.pos.sent_both` or `card.pos.sent_pos`); then `4.1`, with the controller's new values in the form. **Exception:** when Home Assistant gives no time zone (`card.pos.sent_pos`), the zone is not written; a controller with no zone keeps the preset zone in the form, which is a pending change (`A-3`): the button stays shown.
- **Focus (new, accessibility):** when the button holds the focus at the moment it goes (the owner pressed it with the keyboard or a screen reader, and the controller's echo removes it), the focus MUST move to the last visible control of the form (the time zone list, or the zone's name field when « Other » is chosen) as the button goes, and MUST NOT fall back to the start of the page, not even for an instant. With the pointer, no focus rule is needed.

### 4.5 Error: refused or invalid (`SCN-06`)

| Cause | Message (exact) | What the owner can do next | What is preserved |
|---|---|---|---|
| Degrees invalid or empty, « Save » pressed | Toast: « Latitude between -90 and 90, longitude between -180 and 180, in decimal degrees. » / « Latitude entre -90 et 90, longitude entre -180 et 180, en degrés décimaux. » / « Latitud entre -90 y 90, longitud entre -180 y 180, en grados decimales. » (`card.pos.bad_degrees`) | Correct the fields | Everything typed; the button stays (the values still differ) |
| POSIX string invalid, « Save » pressed | Toast « Time zone: invalid POSIX string. » (`card.pos.bad_posix`), with the red hint | Correct the string | Same |
| Zone name invalid, « Save » pressed | Toast « Time zone name: Zone/City, like Asia/Kolkata. » (`card.pos.bad_name`), with the red hint | Correct the name | Same |
| The controller refuses the zone after the write | Toast « The controller refused this time zone: its POSIX string doesn't pass its parser. » (`card.pos.tz_refused`) | Choose another zone | Typed values; the button stays while they differ from the controller's |
| The write is refused (`SCN-13`, page login, service error) | Toast « Refused: {error} » (`common.refused`) | Sign in or retry | Typed values; the button stays |

The French and Spanish of the other lines are the existing ones: `card.pos.bad_posix` « Fuseau horaire : chaîne POSIX invalide. » / « Zona horaria: cadena POSIX no válida. »; `card.pos.bad_name` « Nom du fuseau : Zone/Ville, comme Asia/Kolkata. » / « Nombre de la zona horaria: Zona/Ciudad, como Asia/Kolkata. »; `card.pos.tz_refused` « Le contrôleur a refusé ce fuseau : sa chaîne POSIX ne passe pas son analyse. » / « El controlador rechazó esta zona horaria: su cadena POSIX no pasa su analizador. »; `common.refused` « Refusé : {error} » / « Rechazado: {error} ». **Changed in this state:** only that the button, being shown while the form differs, is where the owner presses to get the reason; no error appears without a press that exists today.

### 4.6 Unavailable: the controller is offline (`SCN-07`)

- No pending change (an untouched form, per § 2: the form is blank or preset because the controller's values are unavailable, and that is not a change): `4.1`, no button. The same holds for the moments of a Home Assistant restart or reconnect.
- Pending change: `4.2` with the button **disabled** (not clickable, exposed as disabled), as today. « Enter » does nothing and shows nothing (`FLW-02`).
- When the controller comes back online, the comparison with the controller's values resumes: the button stays (enabled) if the form still differs, and goes if it does not.

### 4.7 Empty: first use (`SCN-08`)

Covered by the « No position on the controller » case of `4.2`. A controller whose zone is set but whose degrees are empty, with the form untouched, holds nothing different (empty against empty, § 2), so it is `4.1`: no button. The reading of `A-1` is kept there; see the Handoff's known issues for the Product manager.

### 4.8 Not permitted: refused write (`SCN-13`)

Not changed; see the « The write is refused » row of `4.5`.

## 5. Flow `FLW-02`: « Enter » in the form

| State of the form | « Enter » in a field | Toast | Written |
|---|---|---|---|
| Pending change, online (`4.2`) | Saves, as the button does (`4.3`, `4.4`, `4.5`) | The save's toast | What changed |
| No pending change, online (`4.1`) | Nothing is saved | « Nothing changed » / « Rien n'a changé » / « No ha cambiado nada » (`card.pos.unchanged`, the toast of today) | Nothing |
| Offline (`4.6`) | Nothing | None | Nothing |
| Wizard (`SCN-14`) | The wizard's « Continue » (as today); no Save button there | As today | As today |

**« Enter » works whether the button is shown or absent**, in every browser the card supports (Home Assistant's apps included): the form's submit does not depend on the button being drawn.

Chosen: the toast stays on an unchanged form because the owner pressed a key and gets an answer to it, with a text that exists in all three languages; the form's submit does not depend on the button being drawn. Alternative (not chosen, one line): do nothing silently, which is quieter but leaves a keypress with no answer. It changes no capability, so it is not a Question to the human owner.

## 6. Layout when the button appears (`4.1` ↔ `4.2`)

- The button row is the form's last element. When it appears or goes, **only what is under it moves**: the Home Assistant row, and the sections below. Nothing above or beside the field being typed in moves because of the button.
- The height that moves is that of the existing row: the 36 px of the button and the form's 10 px gap (as `.cform`, `.fbtns`, `.btn` today).
- **No blank space is kept** for the button in `4.1`. A reserved empty row would leave a gap under the form in the common case, and the brief asks for the button to go. Alternative (not chosen, one line): reserve the row's height, which stops every move and costs a visible gap.
- The same move already happens today while typing: the zone hint and the sunrise line change their number of lines (`.posnote`), so the form is not a fixed-height block. The button adds one more such move, on the first keystroke that makes a value differ, before the owner reaches for anything under the form.
- Held in both widths (390 and 760 px), and in the three languages: the button's label is one word (« Save », « Enregistrer », « Guardar »), the longest being « Enregistrer » (12 characters), and the row wraps as today (`flex-wrap`). The button is right-aligned at both widths. No overflow, no truncation of the label.

## 7. Patterns (`AG-DES-002`, `FW-REF-DESIGN-103`)

| Element | Pattern | Reference |
|---|---|---|
| The Save button and its row | Existing, unchanged | `.fbtns` and `.btn`, `_wirePos` (`home-assistant/piscine-card.js`) |
| An element shown only when relevant, absent otherwise | Existing: `hidden` on the element, as an example of the pattern (the POSIX fields `[data-posix]`, `.dangerbox`, `.fw-inst`). « Absent » in § 2 is that: not on screen, not in the tab order, not exposed; whether the element stays in the page is the Architect's choice, under the « Enter » rule of § 5 | `[hidden] { display:none !important; }` of the card's style |
| The toasts | Existing, unchanged | `#toast`, `role="status"`, `_toast()` |
| Focus handed to a named control after an action | Existing: the card already moves focus to a control after an action (restart confirmation, password field, alarm minutes) | `focus()` calls of the card, e.g. the « Yes » of the restart confirmation and the password field |

**No new pattern.**

## 8. Accessibility

Conformance target: the Project Context measures none (§2 « Accessibility: not measured »); this item uses **WCAG 2.2 level AA** for the elements it touches (`AG-DES-006`).
- **Without a pointing device:** Tab goes through latitude, longitude, the time zone list, the POSIX and IANA fields when shown, then the Save button when it is shown, then « Use » when shown. « Enter » in a text field submits the form (`FLW-02`). When the button is absent it is skipped: no tab stop is lost or left empty.
- **Name exposed:** a button named « Save » (« Enregistrer », « Guardar »), the text of `card.pos.save`. Disabled while the controller is offline.
- **Presence is not announced.** The button appears as a result of the owner's own typing, and « Enter » saves without it; no live region is added. The result of a save is announced as today, by the toast's `role="status"`.
- **Not by colour alone:** the button's presence is the signal; no colour change carries it. The red invalid hints are text and stay as today.
- **Focus:** § 4.4. The button must not take the focus with it when it goes.

## 9. Variants (`AG-DES-007`)

| Variant | Supported | Difference between states |
|---|---|---|
| Width: phone 390 px, screen 760 px | Both (project default, `CS-10`) | None beyond § 6: the button row is right-aligned in both |
| Languages: English, French, Spanish | All three, complete in the same change | Only the button's label (`card.pos.save`) and the toast texts; they exist today, nothing new |
| Theme: light and dark | Both | None: the button keeps its style |
| Where it shows: the card in Home Assistant (« Controller settings » › « General »), and the controller's own page (the same card, `A-4`) | Both, same behaviour | None |
| The setup wizard's Position step | Out of scope (`NG-4`) | It has no Save button before and after (`SCN-14`) |
| The device page of Home Assistant (the card is shown there too) | As the card | None |

## 10. Texts

No user-visible text is added, edited or removed. The texts this design relies on are the existing keys: `card.pos.save`, `card.pos.unchanged`, `card.pos.saved`, `card.pos.sent_both`, `card.pos.sent_pos`, `card.pos.bad_degrees`, `card.pos.bad_posix`, `card.pos.bad_name`, `card.pos.tz_refused`, `card.pos.posix_invalid`, `card.pos.iana_invalid`, `card.pos.sun_intro`, `card.pos.preset_ha`, `card.pos.preset_browser`, `common.refused`, in `home-assistant/i18n/{en,fr,es}.json`. `EXT-REFINEMENT` of the Project Context: no new text, entity or state code; no published name, id or code is touched.

| Key | English | French | Spanish |
|---|---|---|---|
| `card.pos.save` | Save | Enregistrer | Guardar |
| `card.pos.unchanged` | Nothing changed | Rien n'a changé | No ha cambiado nada |
| `card.pos.saved` | Position saved: today's plan recomputed | Position enregistrée : plan du jour recalculé | Posición guardada: se ha recalculado el plan de hoy |

## 11. Verifying the states (for QA, `AG-DES-009`)

Each state can be put on screen in the card preview (`make card-preview`, `make card-shots`) with the mock: `4.1` is a scenario with a position and the form untouched; `4.2` is the same after a keystroke in latitude; the restore (`SCN-03`) is a keystroke back; offline is a scenario with the controller off. `make card-preview-check CARD_BUNDLE=1` runs each situation in the three languages at both widths and fails on a missing text.
