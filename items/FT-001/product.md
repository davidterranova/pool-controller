# `ART-PRODUCT` FT-001

| | |
|---|---|
| Item | `FT-001`, « Show the Position « Enregistrer » button only when the position changed » |
| Version | 1 |
| Status | `ready` |
| Authoring role | Product manager, Kandev task `7b3acd6e-f8c2-4974-8e53-f1083272bbac`, session `97e832b4-1769-4793-a4d0-2fda80040207` |
| Date | 2026-12-05 |
| Class | `XS`: this is the combined refinement document in the sense of `FW-CPX-010`; criteria, design (changed states only), option and plan are added by their roles below |

Sources: `B1` is the first sentence of the brief ([brief.md](brief.md)), `B2` its second sentence. Revision read for the current behaviour: `main` at `712b71a`.

## 1. Problem statement

| User | Current situation | Shortfall | Source |
|---|---|---|---|
| Pool owner using the Home Assistant card, tab « Réglages contrôleur » › « Général », section Position | The Position form always shows the « Enregistrer » button (`card.pos.save`), whether or not latitude, longitude or time zone differ from what the controller holds. A press with nothing to write shows « Rien n'a changé » | A button that offers an action when there is none; the owner cannot tell from the screen whether anything is waiting to be saved | `B1` |
| Same owner, once they edit the position | The button is there | None today. The brief asks that this stays true: the button must be visible whenever the position differs | `B2` |
| Pool owner on the controller's own page | The page draws the same card variants (`webui/piscine-card.js` is a link to `home-assistant/piscine-card.js`), so it has the same always-visible button | The same shortfall. The brief names Home Assistant only: see assumption `A-4` | `B1` (extended by `A-4`) |

## 2. Goals and non-goals

| ID | Goal | Serves |
|---|---|---|
| `G-1` | The Position section shows « Enregistrer » only when what the form holds differs from what the controller holds | `B1` |
| `G-2` | As soon as the owner changes the location, « Enregistrer » is there to save it | `B2` |

Non-goals:
- `NG-1` The other « Enregistrer » buttons of the card (access passwords, `card.acc.save`) and every other section's buttons. The brief names the Position section only.
- `NG-2` How the position is saved: values written, order, confirmation, the toasts « Position enregistrée… » and « Rien n'a changé ».
- `NG-3` The « Utiliser » button that sends Home Assistant's position and zone, and its row.
- `NG-4` The setup wizard's Position step: it has no « Enregistrer » (its « Continue » saves) and keeps none.
- `NG-5` New or reworded texts. The button's label stays « Enregistrer » (« Save », « Guardar »).
- `NG-6` Any entity, option or state code: none is added, renamed or removed.

## 3. Scenarios

All scenarios: user type = pool owner; `user-facing` = yes. « Changed » is defined in `A-1`.

| ID | Precondition | Trigger | Expected outcome |
|---|---|---|---|
| `SCN-01` | The controller has a position and zone; the owner opens « Réglages contrôleur » › « Général » | The Position section is shown, nothing typed | No « Enregistrer » button in the section. The fields, the sunrise and sunset check and the Home Assistant row are shown as today |
| `SCN-02` | As `SCN-01` | The owner changes latitude, longitude or the time zone so that it differs from the controller's | « Enregistrer » appears in the section and works as today |
| `SCN-03` | `SCN-02` happened | The owner puts the original values back | « Enregistrer » disappears again |
| `SCN-04` | As `SCN-01` | The owner presses « Utiliser » (Home Assistant's position) and the controller confirms | The form shows the new values and « Enregistrer » is not shown, since nothing remains to save |
| `SCN-05` | `SCN-02` happened | The owner presses « Enregistrer » and the controller confirms | The toast of today shows, the form shows the saved values, and « Enregistrer » disappears |

Error and alternative scenarios (checked against invalid input, missing permission, unavailable dependency, empty or first use, repeated or concurrent action, interruption midway):

| ID | Case | Expected outcome |
|---|---|---|
| `SCN-06` | Invalid input: a value that cannot be a position (not a number, latitude outside −90..90, longitude outside −180..180, an invalid POSIX string or zone name) or an emptied field | The value differs from the controller's, so « Enregistrer » is shown, and the form's hint says what is wrong (`A-2`). Pressing it shows today's error toast and writes nothing |
| `SCN-07` | Unavailable dependency: the controller is offline | Unchanged form: no button. Changed form: the button is shown and disabled, as today |
| `SCN-08` | Empty or first use: the controller has no position (latitude, longitude empty, zone unset) and the form presets a zone from Home Assistant or the browser | Per `A-3`, the preset counts as a change, so the button is shown from the start; saving with empty degrees gives today's error toast |
| `SCN-09` | Concurrent action: another client changes the position while the owner has typed nothing | The form takes the new values (as today) and « Enregistrer » stays hidden |
| `SCN-10` | Concurrent action: another client changes the position while the owner has typed something | The typed values stay (as today); the button follows the comparison with the controller's new values (`SCN-02`, `SCN-03`) |
| `SCN-11` | Interruption midway: the owner types, then the language changes (the form is redrawn and keeps what was typed) | The button's presence follows the same comparison; its label is in the new language |
| `SCN-12` | Repeated action: « Enter » pressed in a field of an unchanged form | Not applicable to the button: the form's submit still writes nothing and shows « Rien n'a changé » as today. Whether that stays is for design and criteria |
| `SCN-13` | Missing permission: the controller refuses the write (page login) | Not changed: today's refusal handling applies once the button is pressed. No new case |
| `SCN-14` | Wizard (first setup) | Not applicable: no « Enregistrer » there (`NG-4`) |

## 4. Scope

In scope:

| Entry | Goal |
|---|---|
| `SC-1` The visibility of « Enregistrer » in the Position section of the card, as shown in Home Assistant | `G-1`, `G-2` |
| `SC-2` The same section on the controller's page, which draws the same card code (`A-4`) | `G-1`, `G-2` |
| `SC-3` Checks of the card's situations, in the three languages and at 390 and 760 px, with the button present and absent | `G-1`, `G-2` (the Project Context's `CS-10`) |

Out of scope: `NG-1` to `NG-6`, each with its reason above.

## 5. Dependencies and constraints

- Dependencies: none (no other item; board and `items/` checked).
- Constraints that come from the Project Context (§3.2 of it), not from the brief: all three languages complete in the same change, and no new text is expected (`NG-5`); a change to the card needs a new `VERSION` (`chore: x.y.z`, `feat` is a minor); published names and codes are never renamed (`NG-6`); the card is checked at 390 and 760 px in `en`, `fr`, `es`; the card is built into the controller's page, which reaches controllers by firmware release with Auto Update (the item is shipped through the usual PR and release, not by this item).
- The brief states no deadline and no compatibility constraint.
- Current behaviour, for the record (not a prescription): `home-assistant/piscine-card.js`, `_wirePos` (the form and the button), `_savePos` (the « same » result), `_renderPos` (the button's disabled state), at `712b71a`.

## 6. Risks (M, L)

Omitted: class XS (`FW-CPX-004`).

## 7. Assumptions

The brief is silent on these. Each is a provisional assumption, with its Question in [journal.md](journal.md). They are non-blocking: a wrong one is corrected in this document before `G-RELEASE`, and no other role's finished work depends on it yet.

| ID | Assumption | Question |
|---|---|---|
| `A-1` | « Changed » means: the form's values, read as `_savePos` would write them, differ from the controller's. Typing and then putting the original values back is « not changed ». It does not mean « the owner touched a field » | `Q-01` |
| `A-2` | A value that is invalid or empty counts as changed: the button is shown so that the form's error is reachable | `Q-02` |
| `A-3` | On a controller with no position, the zone preset from Home Assistant or the browser counts as a change, so the button is shown | `Q-03` |
| `A-4` | The controller's own page follows the card (same section, same behaviour); the brief's mention of Home Assistant is where the owner sees it, not a limit | `Q-04` |
| `A-5` | The brief is read as intake-complete: Problem = the always-visible button, Desired outcome = `B1` and `B2`, Known constraints = those of the Project Context, Dependencies = none. The brief is not edited | `Q-05` |

## 8. Classification

**`user-facing`: yes.** A control of the card (and of the page's copy of it) appears and disappears; a person sees it. Under `FW-CPX-004`, `FW-REF-DESIGN` is therefore not skipped: for class XS it covers the changed states only, in this combined document. No skip Decision is recorded (`D-03`).

**Provisional complexity class: `XS`** (`FW-CPX-001`). Evaluation, with evidence:

| Trigger or condition | Result | Evidence |
|---|---|---|
| L1: more than `P-L-INCREMENTS` (5) increments | false | One increment is expected |
| L2: spans more than one separately deployable component | false | One source file changes (`home-assistant/piscine-card.js`). The page's copy is a link to it, so there is one change set. It reaches the card (HACS) and the page (firmware bundle) through one release. The Architect re-evaluates this at `FW-REF-PLAN` (`FW-CPX-002`) |
| L3: incompatible change to a consumed contract | false | No entity, id, option, code, setting, file format or protocol changes (`NG-6`) |
| L4: migrates persisted data | false | Nothing stored changes |
| L5: cannot be undone by reverting its change sets | false | A revert, released as a new version, restores today's behaviour |
| X1: estimated change within `P-XS-SIZE` (50 lines) | true (estimate) | A few lines in one function plus a card-preview scenario or two, excluding generated files and fixtures (`P-INCREMENT-SIZE`). To be confirmed by the Architect |
| X2: not security-sensitive | true | Surfaces (a) to (l) all false. (e) personal data: the position is personal data, but the item adds no read, write, storage, transmission or display of it; it changes whether a button is shown. (a)–(d), (f)–(l): nothing touched |
| X3: no L trigger | true | L1 to L5 false |
| S1: one increment within `P-INCREMENT-SIZE` | true | |
| S2: one deployable component | true | See L2 |
| S3: no new or changed contract consumed outside the increment | true | See L3 |
| S5: no new user-facing flow; only states of existing flows change | true | The Position form and its save stay; one control's visibility changes |
| S6: can be undone by reverting its change set | true | See L5 |

Classes raise only (`FW-CPX-003`); X1 is the weakest entry, being an estimate, and any role that sees the change exceed 50 lines raises the class to `S`.

**`security-sensitive`: no** (provisional; `FW-REF-CRITERIA` classifies against the surfaces of Project Context §3.4).

**Core scenarios touched** (Project Context §1.1): `CS-10` (the card in three languages and two widths), `CS-08` (the wizard's Position step must not change). None of `CS-01` to `CS-07`: no relay, freeze, schedule or update code is involved.
