# `ART-JOURNAL` FT-001

Append-only (board-core §3.3). The only fields ever updated are a Question's or Request's status and answer fields. A correction is a new entry that references the one it corrects.

---

## Decision `D-01`: promote (`G-INTAKE`), 2026-12-05

| Field | Value |
|---|---|
| Kind | `gate` (`G-INTAKE`), outcome `promote`: **received indirectly, to confirm** |
| Decided by | David Terranova, human owner |
| How received | The human created this task on the `Harness · Feature` board and started it (Kandev, 2026-12-05 21:20 UTC, external id `ui-task-create/32330baf-3fad-44d2-9541-e2d1d8eefd47`). There is no explicit `APPROVE G-INTAKE` message. Recorded by: Product manager, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session 97e832b4-1769-4793-a4d0-2fda80040207 |
| Statement | The task's creation and start is treated as the human's promotion of the item: a human put it in the harness's refinement column with a brief, and the brief states no urgency (no `expedited`) |
| Rationale | `AG-PM-102`: a role picks up only an item whose `promote` Decision by the human is recorded. This is the nearest record there is. The human can reject it at any time; it is also listed as `A-5`'s companion in `Q-05` |
| Artifacts affected | none |

---

## Decision `D-02`: intake check (`FW-INPUT-001`), 2026-12-05

| Field | Value |
|---|---|
| Kind | `intake` |
| Decided by | Product manager, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session 97e832b4-1769-4793-a4d0-2fda80040207 |
| Statement | The brief ([brief.md](brief.md) version 1) is two sentences. Intent is present (`B1`, `B2`). Problem, Desired outcome, Known constraints and Dependencies are not written as sections. The Product manager does not complete the brief (`AG-PM-102`). It reads them from the text and goes on, writing that reading down as assumption `A-5` and Question `Q-05`, instead of sending a two-line UI fix back through `LB-01` |
| Rationale | The Problem and Desired outcome follow directly from the two sentences. Constraints come from the Project Context. Dependencies: none on the board (`FW-TODO-003`). A wrong reading costs one corrected `product.md` before the only gate (`G-RELEASE`) |
| Checks | `FW-TODO-001` met under that reading, flagged. `FW-TODO-002`: human owner = David Terranova (`P-DEFAULT-OWNER`); priority: not set by the human, `P3` recorded for ordering (a wrong display, Project Context §2.2), for the human to change. `FW-TODO-003`: none, no other item exists. `FW-INPUT-002`: the board holds no other item. `FW-INPUT-103`: no dependency |
| Artifacts affected | `item.md`, `product.md` (Assumptions) |
| Related | `Q-05`, `D-01` |

---

## Decision `D-03`: `FW-REF-DESIGN` is not skipped, 2026-12-05

| Field | Value |
|---|---|
| Kind | `routing` |
| Decided by | Product manager, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session 97e832b4-1769-4793-a4d0-2fda80040207 |
| Statement | The item is `user-facing` (a button of the card appears and disappears), so no skip Decision for `FW-REF-DESIGN` is made (`FW-CPX-004`, `AG-PM-104`). For class XS the sub-phase covers the changed states only, in the combined document |
| Rationale | `product.md` §8. The step instructions ask for a skip Decision only for an item that is not user-facing |
| Artifacts affected | `product.md` version 1 |

---

## Handoff `H-01`: claim of `FW-REF-PRODUCT` (`FW-INPUT`), 2026-12-05

| Field | Value |
|---|---|
| Phase | `FW-INPUT` |
| Role and instance | Product manager, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session 97e832b4-1769-4793-a4d0-2fda80040207 |
| Date | 2026-12-05 |
| Reason | `exit` of `FW-INPUT`, within the same session as `FW-REF-PRODUCT` |
| Transition | Input → In Refinement (the harness's move) |
| Work done | Created `items/FT-001/` (the project had no `items/`; next free ID `FT-001`) with `item.md`, `journal.md`, `brief.md` (the task description verbatim). Ran the intake check (`D-02`). Recorded the claim on `FW-REF-PRODUCT` in `item.md` (`FW-INPUT-003`). `FW-INPUT-101`: only `item.md` and `journal.md` were created in this phase's part (`brief.md` is the verbatim brief, required by harness-common §2) |
| Exit criteria | `FW-INPUT-001` met, flagged: [`D-02`](#decision-d-02-intake-check-fw-input-001-2026-12-05). `FW-INPUT-002` met: no other item waits. `FW-INPUT-003` met: `item.md` `claims` |
| Known issues | (1) **The harness path in the task prompt does not exist**: `/Users/davidterranova/Documents/development/personnal/ai-harness`. The harness is at `/Users/davidterranova/Developer/ai-harness` (it has `docs/agents/product-manager.md`, `kandev/projects/esp-swimmingpool/PROJECT-CONTEXT.md`). Read-only use of that copy, at `c595ed5`, is a deviation the human should confirm. The Project Context's own `Repository` row also names the old path. (2) The Kandev executor is local, on the repository's main checkout (no task worktree). The branch `feat/FT-001-position-save-only-when-changed` was created from `main` (`712b71a`) so that nothing is committed to the trunk. (3) `D-01`: no explicit promote |
| Next action | `FW-REF-PRODUCT` (same session) |

---

## Question `Q-01`: what counts as « changed », 2026-12-05

| Field | Value |
|---|---|
| id | `Q-01` |
| Asking role | Product manager |
| Addressee | Human owner (`FW-QST-003` (a): intent behind an ambiguous goal) |
| Phase | `FW-REF-PRODUCT` |
| Date | 2026-12-05 |
| Question | « Nothing has been changed » (`B1`): does it mean the form equals what the controller holds, or that the owner has not touched a field? |
| Context | `product.md` §1, §3 (`SCN-02`, `SCN-03`), `A-1`. Today the card already knows « same » (`_savePos` returns it when nothing differs) |
| Options | (1, recommended) The form equals the controller's values: typing then restoring the originals hides the button again. (2) The owner has touched a field: the button appears at the first keystroke and stays until saved |
| Recommended answer | Option 1: it matches « in case nothing has been changed » and « in case location is changed » as stated |
| Blocking | no |
| Provisional assumption | `A-1` = option 1 |
| Status | `answered` |
| Routed to | human owner |
| Answer / answered by / date | Human owner (David Terranova), 2026-12-05, chat message, verbatim: « following your recommandations ». Recorded as option 1, the recommended one, for this Question, by Product manager, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session f60dfbab-073a-41fb-a1a1-69d1d7239727 (the message names no Question: it was sent after the exit Handoff `H-04` listed `Q-01`–`Q-05` and `Q-09` as open, each with its recommended option first; see `D-05`) |

## Question `Q-02`: invalid or empty input, 2026-12-05

| Field | Value |
|---|---|
| id | `Q-02` |
| Asking role | Product manager |
| Addressee | Human owner (`FW-QST-003` (a)) |
| Phase | `FW-REF-PRODUCT` |
| Date | 2026-12-05 |
| Question | When the owner types something invalid or empties a field, is the button shown? |
| Context | `product.md` `SCN-06`, `A-2` |
| Options | (1, recommended) Shown: the value differs, and the hint and the error toast explain. (2) Hidden until the value is valid: the owner sees no button and only the hint |
| Recommended answer | Option 1: a hidden button next to a typed value reads as « nothing to save », which is untrue |
| Blocking | no |
| Provisional assumption | `A-2` = option 1 |
| Status | `answered` |
| Routed to | human owner |
| Answer / answered by / date | Human owner (David Terranova), 2026-12-05, chat message, verbatim: « following your recommandations ». Recorded as option 1, the recommended one, for this Question, by Product manager, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session f60dfbab-073a-41fb-a1a1-69d1d7239727 (the message names no Question: it was sent after the exit Handoff `H-04` listed `Q-01`–`Q-05` and `Q-09` as open, each with its recommended option first; see `D-05`) |

## Question `Q-03`: the preset zone on a controller with no position, 2026-12-05

| Field | Value |
|---|---|
| id | `Q-03` |
| Asking role | Product manager |
| Addressee | Human owner (`FW-QST-003` (a)) |
| Phase | `FW-REF-PRODUCT` |
| Date | 2026-12-05 |
| Question | On a controller that has no position, the form presets a time zone (from Home Assistant or the browser). Does that preset count as a change? |
| Context | `product.md` `SCN-08`, `A-3` |
| Options | (1, recommended) Yes: the button is shown from the start, which is where a new owner saves. (2) No: only what the owner types counts, so the button shows after the first edit |
| Recommended answer | Option 1: the save writes that zone too, so it is something waiting to be saved |
| Blocking | no |
| Provisional assumption | `A-3` = option 1 |
| Status | `answered` |
| Routed to | human owner |
| Answer / answered by / date | Human owner (David Terranova), 2026-12-05, chat message, verbatim: « following your recommandations ». Recorded as option 1, the recommended one, for this Question, by Product manager, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session f60dfbab-073a-41fb-a1a1-69d1d7239727 (the message names no Question: it was sent after the exit Handoff `H-04` listed `Q-01`–`Q-05` and `Q-09` as open, each with its recommended option first; see `D-05`) |

## Question `Q-04`: the controller's own page, 2026-12-05

| Field | Value |
|---|---|
| id | `Q-04` |
| Asking role | Product manager |
| Addressee | Human owner (`FW-QST-003` (a): whether something is in scope) |
| Phase | `FW-REF-PRODUCT` |
| Date | 2026-12-05 |
| Question | The brief names Home Assistant. The controller's page shows the same Position section from the same code. Should the page change too? |
| Context | `product.md` §1 (third row), `SC-2`, `A-4` |
| Options | (1, recommended) Yes, one behaviour everywhere: the page's card is the same one (`webui/piscine-card.js` links to `home-assistant/piscine-card.js`). (2) Home Assistant only: the page keeps an always-visible button, which needs the card to tell the two apart |
| Recommended answer | Option 1: the project's rule is one card implementation shared by Home Assistant and the page (Project Context §3.3) |
| Blocking | no |
| Provisional assumption | `A-4` = option 1 |
| Status | `answered` |
| Routed to | human owner |
| Answer / answered by / date | Human owner (David Terranova), 2026-12-05, chat message, verbatim: « following your recommandations ». Recorded as option 1, the recommended one, for this Question, by Product manager, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session f60dfbab-073a-41fb-a1a1-69d1d7239727 (the message names no Question: it was sent after the exit Handoff `H-04` listed `Q-01`–`Q-05` and `Q-09` as open, each with its recommended option first; see `D-05`) |

## Question `Q-05`: reading of the brief and the promote, 2026-12-05

| Field | Value |
|---|---|
| id | `Q-05` |
| Asking role | Product manager |
| Addressee | Human owner (`FW-QST-003` (a)) |
| Phase | `FW-INPUT` |
| Date | 2026-12-05 |
| Question | Do you confirm (i) the creation of the task is your `G-INTAKE` `promote` (`D-01`), and (ii) the reading of the brief in `D-02` and `A-5` (the brief has no Problem, Constraints or Dependencies sections)? |
| Context | `D-01`, `D-02`, `brief.md`, `product.md` §7 |
| Options | (1, recommended) Confirm both: carry on. (2) Amend the brief yourself, so that `FW-REF-PRODUCT` re-enters on a changed brief (`AG-PM-203`) |
| Recommended answer | Option 1: the item is small and nothing in it depends on a missing section |
| Blocking | no |
| Provisional assumption | `A-5`; `D-01` stands |
| Status | `answered` |
| Routed to | human owner |
| Answer / answered by / date | Human owner (David Terranova), 2026-12-05, chat message, verbatim: « following your recommandations ». Recorded as option 1, the recommended one, for this Question, by Product manager, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session f60dfbab-073a-41fb-a1a1-69d1d7239727 (the message names no Question: it was sent after the exit Handoff `H-04` listed `Q-01`–`Q-05` and `Q-09` as open, each with its recommended option first; see `D-05`) |

The five Questions are non-blocking: the exit Handoff carries them to the human, and each provisional assumption is in `product.md` §7 for `G-RELEASE` (`FW-CPX-010`, `FW-REF-006`). They were not put to the human with `ask_user_question`, which stops the session until answered, because none of them blocks `FW-REF-PRODUCT` or the next sub-phases.

---

## Handoff `H-02`: exit of `FW-REF-PRODUCT`, 2026-12-05

| Field | Value |
|---|---|
| Phase | `FW-REF-PRODUCT` |
| Role and instance | Product manager, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session 97e832b4-1769-4793-a4d0-2fda80040207 (one session, about 30 tool calls; Kandev does not meter turns) |
| Date | 2026-12-05 |
| Reason | `exit` |
| Transition | In Refinement → next sub-phase (the harness's move: `FW-REF-DESIGN`, changed states only, then `FW-REF-CRITERIA`) |
| Work done | `product.md` version 1, `ready`: problem per user, goals `G-1`, `G-2`, non-goals `NG-1`–`NG-6`, scenarios `SCN-01`–`SCN-14`, scope `SC-1`–`SC-3`, five assumptions, classification. Overlap search done |
| Work remaining | `FW-REF-DESIGN` (Designer): states of the Position section with and without the button, layout shift when it appears, « Enter » on an unchanged form (`SCN-12`). `FW-REF-CRITERIA` (Product manager): criteria in the form of `AG-PM-003`, non-functional categories, `security-sensitive` confirmation, QA verifiability. Then technical option and plan (Architect), who re-evaluate the class (`X1`, `L2`). `EXT-REFINEMENT` of the Project Context: no new text, entity or state code is expected (`NG-5`, `NG-6`); the Architect confirms |
| Location and revision of work in progress | Branch `feat/FT-001-position-save-only-when-changed` from `main` `712b71a`; `items/FT-001/`, committed as `docs(items): FT-001 product spec`. No scratch line. No process, environment or resource started |
| Known issues | See `H-01` (harness path; local executor on the main checkout; no explicit promote). The **Scenarios section is complete**: `FW-REF-DESIGN` and `FW-REF-CRITERIA` can start now |
| Overlapping open items | none found (board `Harness · Feature`: this task only; `items/`: none before; open PRs: #83 only, the S3 panel, which does not cover these scenarios) |
| Exit criteria | `FW-REF-PRODUCT-001` met: every section required for class XS is complete (Risks omitted for XS), `product.md` §1–§5, §7, §8. `-002` met: `SC-1`–`SC-3` each name `G-1` or `G-2`, and each goal cites `B1` or `B2`. `-003` met: `product.md` §8 and `item.md` (`user-facing` yes, class `XS` provisional, triggers evaluated). `-004` met: no Question about `ART-PRODUCT` is `open` and blocking (`Q-01`–`Q-05` are non-blocking). `-005` met: `A-1`–`A-5` in `product.md` §7. `-006` met: overlap result above. `-007` met: `product.md` status `ready` |
| Next action | The harness moves the card to `FW-REF-DESIGN` |

---

## Question `Q-06`: feasibility of `ART-DESIGN` version 1, 2026-12-05

| Field | Value |
|---|---|
| id | `Q-06` |
| Asking role | Designer, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session c914dfe4-d81e-469c-adfc-9de02b651731 |
| Addressee | Architect (consultation, run as a subagent of the asker, harness-common §5) |
| Phase | `FW-REF-DESIGN` (`AG-DES-009`, `FW-REF-DESIGN-003`) |
| Date | 2026-12-05 |
| Question | Is [design.md](design.md) version 1 feasible in the card (`home-assistant/piscine-card.js` at `main` `712b71a`), and at what cost? Specifically: (1) **new patterns**: none claimed; (2) **states that need data or timing the card may not have**: `4.2`/`4.3`/`4.4`, the button's presence is the comparison of the form (as `_savePos` reads it) with the controller's states at every render, input and state push, and it goes on the controller's echo after a save, including the zone's POSIX echo; `4.1` after « Use » (`_posFromHa`); `SCN-10` (a concurrent change while typing); (3) **« Enter » on an unchanged form** (`FLW-02`) toasts « Nothing changed » and must not depend on the button being drawn (the submit handler reads the button today); offline it does nothing; (4) **focus** (§ 4.4): after a keyboard save the focus goes to the last visible control of the form, not to the page start; (5) **variants**: 390 and 760 px, en/fr/es, light and dark, the page's copy of the card (`webui/piscine-card.js` is a symlink), the wizard (no button, `NG-4`) |
| Context | `design.md` §3–§9; `product.md` `SCN-01`–`SCN-14`, `A-1`–`A-4`; `X1` (50 lines) is the class XS size limit |
| Options | none: a consultation, answered with objections (each naming the section, the problem and a proposed change) or « no objection » (`AG-COMMON-204`) |
| Recommended answer | no objection |
| Blocking | yes for `FW-REF-DESIGN-003` (the exit), not for other roles |
| Provisional assumption | none |
| Status | `answered` (on version 1; re-asked on version 2 as `Q-07`) |
| Routed to | Architect (subagent of Designer, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session c914dfe4-d81e-469c-adfc-9de02b651731) |
| Answer / answered by / date | Architect (subagent), 2026-12-05, reviewed `design.md` version 1, code at `main` 712b71a. **Point 1** minor objection: § 7 must say what « absent » means. **Point 2** objections: offline entities are unavailable, so a literal comparison shows the button on an untouched offline form (§ 4.6); empty degrees give `null !== NaN`, which contradicts § 4.7, and treating null as NaN would hide the button for unparsable text over an empty controller (A-2); the form rounds degrees to 0.01° but the controller's value is raw, so an untouched form can differ (a shared helper with `_savePos` would change its « same » result, touching `NG-2`); while the cursor is in a field the form is not refilled, so SCN-09's « hidden » does not hold then; after « Use » without a zone, a controller with no zone keeps the preset and the button stays. Echo timing: no flicker beyond `_savePos`'s wait for Setup State (up to 3 s). **Point 3** major objection: the submit handler reads the button and would throw if it were removed; with more than one text field, Enter needs a default submit button, so removing the button from the page makes Enter do nothing; keep it in the page and hidden, or add a key handler (Safari/iOS unverifiable in the preview, Chromium only). **Point 4** objection: the focus move must happen as the button goes, before the handler ends (the echo can remove it first). **Point 5** no objection. Estimate: about 35 to 50 lines, borderline for `X1`; a unit test of a helper or a typing hook would pass 50 and make the class `S`. Preview: state 4.1 exists (`normal-controller`, `sections`); 4.2 needs a scenario with unknown position and zone (about 4 lines) and, for typed values and offline with a pending change, a typing hook in `tools/card-preview/index.html` (about 8 lines) |

**Designer's resolution (version 2 of `design.md`):** point 1: § 7 defines « absent » and leaves whether the element stays in the page to the Architect. Point 2: § 2 gets the per-field rules (degrees at 0.01°; empty over empty is no change; empty over a held value and unparsable text differ; offline: pending only if the owner edited since the last fill) and the cursor-in-field limit; § 4.4 narrows « Use »; § 4.6 and § 4.7 follow. The helper-versus-`_savePos` question is left to the Architect: the design asks for the pending-change test only and does not change what `_savePos` writes or reports (`NG-2`). Point 3: § 5 requires « Enter » to work with the button shown or absent, in every supported browser, and leaves the mechanism to the Architect (`FW-REF-DESIGN-102`). Point 4: § 4.4 requires the focus to move as the button goes. No scenario, goal or scope entry is added (`FW-REF-DESIGN-101`).

---

## Question `Q-07`: feasibility of `ART-DESIGN` version 2, 2026-12-05

| Field | Value |
|---|---|
| id | `Q-07` |
| Asking role | Designer, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session c914dfe4-d81e-469c-adfc-9de02b651731 |
| Addressee | Architect (subagent, the instance that answered `Q-06`, resumed) |
| Phase | `FW-REF-DESIGN` (`FW-REF-DESIGN-003`: the Question is about the current version) |
| Date | 2026-12-05 |
| Question | Are the objections of `Q-06` resolved in `design.md` version 2 (§ 2, 4.4, 4.6, 4.7, 5, 7)? Does version 2 prescribe an implementation technology anywhere? Does the estimate still fit class XS? |
| Options | none: a consultation |
| Recommended answer | no objection |
| Blocking | yes for `FW-REF-DESIGN-003` |
| Status | `answered` |
| Routed to | Architect (subagent of Designer, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session c914dfe4-d81e-469c-adfc-9de02b651731) |
| Answer / answered by / date | Architect (subagent), 2026-12-05, reviewed `design.md` version 2: **no objection** on the five points (patterns, comparison and timing, « Enter », focus, variants); no implementation technology prescribed (§ 7 cites `hidden` only as the existing pattern; optional tidy-up applied: « as an example of the pattern »). Notes for later roles: the preview is Chromium only, so « every supported browser » (Safari, the Home Assistant apps) cannot be verified with the card-preview tooling: the Architect will specify the mechanism in the RFC (an explicit Enter handler if the button stays in the page), or QA's check is manual on the Home Assistant app. Size: 35 to 50 lines, borderline for `X1`; a typing hook in the preview (about 8 lines), a unit test of the comparison or an Enter handler can pass 50 and raise the class to `S`. Effect on the Designer's artifact: no change besides the tidy-up |

---

## Handoff `H-03`: exit of `FW-REF-DESIGN`, 2026-12-05

| Field | Value |
|---|---|
| Phase | `FW-REF-DESIGN` |
| Role and instance | Designer, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session c914dfe4-d81e-469c-adfc-9de02b651731 (about 25 tool calls, 2 consultation subagents; Kandev does not meter turns) |
| Date | 2026-12-05 |
| Reason | `exit` |
| Transition | `FW-REF-DESIGN` → next (the harness's move; `FW-REF-CRITERIA` can run, the Architect's sub-phases follow) |
| Work done | `design.md` version 2, `ready`, based on `product.md` version 1: flows `FLW-01`, `FLW-02`; changed states only (class XS); layout when the button appears (no reserved space, only what is under the form moves); accessibility, variants, texts (none new). Feasibility asked as `Q-06` (version 1, objections) and `Q-07` (version 2, no objection) |
| Exit criteria | `FW-REF-DESIGN-001` met: every section required for class XS is complete (flows § 3, states § 4–§ 5, representations in each state, content § 4.5 and § 10, patterns § 7, accessibility § 8, variants § 9). `-002` met: § 3 coverage line: `SCN-01`–`SCN-14` each in a flow (`SCN-13` and `SCN-14` as unchanged states and a variant) and each flow cites scenarios. `-003` met: `Q-07`, `answered`, no objection, on version 2 (`Q-06`'s objections are resolved in it, see `Q-06`). `-004` met: no Question whose answer belongs in `ART-DESIGN` is open and blocking. `-005` met: `design.md` header names `ART-PRODUCT` version 1, `ready`. `-006` met: `design.md` status `ready`. `FW-REF-DESIGN-101` to `-103`: no scenario, goal or scope entry added; no technology prescribed; existing patterns only, none new |
| Known issues | For the **Product manager** (`FW-REF-CRITERIA`): (1) `SCN-06` says « the form's hint says what is wrong »: only the time zone has an inline hint today; invalid or empty degrees are explained by the toast on pressing « Save » (`card.pos.bad_degrees`). The design adds no new text (`NG-5`), so the criteria should word `SCN-06` that way. (2) `SCN-09` says the button stays hidden: while the owner's cursor is in a field the form is not refilled, so the button shows until it leaves (`design.md` § 2, a limit as today). (3) Offline, an untouched form has no pending change (§ 2); `SCN-07` holds. (4) Degrees are compared at 0.01° (§ 2); the pending-change test may differ from `_savePos`'s « same » for a controller value such as 48.8566 set by an automation: `_savePos` is not to change (`NG-2`). (5) After « Use » without a zone from Home Assistant, a controller with no zone keeps the button (§ 4.4, `A-3`). (6) A controller with a zone set and empty degrees, untouched, has no button (§ 4.7). For the **Architect** (`FW-REF-TECH`): « Enter » must work with the button shown or absent (the submit handler reads the button today, and implicit submission needs a default button with two text fields); Safari and the Home Assistant apps are not covered by the Chromium-only preview; the focus must move before the button goes (§ 4.4); the size is borderline for `X1`; the preview needs a scenario with unknown position and zone, and a typing hook for typed values (`design.md` § 11) |
| Location and revision of work in progress | Branch `feat/FT-001-position-save-only-when-changed`; `items/FT-001/` committed as `docs(items): FT-001 design`. No scratch line, no process, environment or resource started; the two subagents are finished |
| Next action | `FW-REF-CRITERIA` (Product manager) in parallel with or before `FW-REF-TECH` |

---

## Question `Q-08`: verifiability of `ART-CRITERIA` version 1, 2026-12-05

| Field | Value |
|---|---|
| id | `Q-08` |
| Asking role | Product manager, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session f60dfbab-073a-41fb-a1a1-69d1d7239727 |
| Addressee | QA (consultation, run as a subagent of the asker, harness-common §5) |
| Phase | `FW-REF-CRITERIA` (`FW-REF-CRITERIA-004`) |
| Date | 2026-12-05 |
| Question | For each `active` criterion of [criteria.md](criteria.md) version 1 (`SC-F-01`–`SC-F-32`, `SC-N-01`–`SC-N-13`): can QA write the verification steps from the criterion alone, with the stated method, in the environment the Project Context gives agents (the card preview with its mock, `make mock-webui`, host commands; no hardware)? Set the Verifiability field of each to `confirmed` with the date, or leave it `pending QA` and raise an objection naming the criterion, what cannot be verified and a proposed wording or method |
| Context | `criteria.md`; `product.md` version 1; `design.md` version 2 § 11; Project Context §4 and §5. Known: the card preview is Chromium only; `SC-F-27` is a `real-target-check` for the owner; several criteria need a typing hook and a scenario with unknown position and zone that the preview lacks today (`design.md` § 11): their pass conditions are written for the preview as it will be after the change, and QA should say if a pass condition cannot be met even then |
| Options | none: a consultation, answered with `confirmed` per criterion, or objections (`AG-COMMON-204`) |
| Recommended answer | `confirmed` on every `active` criterion |
| Blocking | yes for `FW-REF-CRITERIA-004` (the exit), not for other roles |
| Provisional assumption | none |
| Status | `answered` |
| Routed to | QA (subagent of Product manager, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session f60dfbab-073a-41fb-a1a1-69d1d7239727) |
| Answer / answered by / date | QA (subagent of Product manager, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session f60dfbab-073a-41fb-a1a1-69d1d7239727), 2026-12-05, on `criteria.md` version 1, from the specification and a read of `tools/card-preview/`, `piscine-card.js` and the mock (nothing run: the Playwright image is not on the machine). **Round 1:** 40 criteria `confirmed` with a procedure each (card preview in Chromium driven by an ad hoc Playwright script; snapshot of `#posSec`; call log of `fake-hass`; baseline worktree at `712b71a`; `shoot.mjs --text` diff; `make mock-webui`; host commands). **Five objections:** `SC-N-04` (O1: « never `body`, not even for an instant » cannot be observed; Chromium fires no focus event when the focused element is removed) · `SC-F-10` (O2: only the pointer is blocked while busy, `.btn.busy{pointer-events:none}`; the submit handler has no busy guard) · `SC-F-25` (O3: `_savePos` compares the typed 48.86 with the raw 48.8566 and would write) · `SC-N-02` (O4: QA cannot know the owner's position) · `SC-N-08` (O5: `card-preview-check` opens the light theme only). **Notes:** the half-way values 45.765–45.769 are unspecified (`SC-F-07`); `SC-F-32` must read in the same task as the input event; `SC-F-27` is a `real-target-check` that only the owner's report can meet; with four text fields and no button, implicit submission is not guaranteed even in Chromium. **Needs for the preview and mock** (stated as needs, for the Architect and the Code writer): N1 scripted steps and assertions in `shoot.mjs --check`, and its run printing the scenarios it covered; N2 scenarios for unknown position and zone, zone set with unknown degrees, 4-decimal degrees, controller position different from Home Assistant's; N3 a per-scenario `config` in `fake-hass.js` (Home Assistant position without a zone; browser-zone preset); N4 failure modes in the stand-in (refused write; zone written but never echoed; optionally a held echo); N5 a call and toast record readable in `shot` mode; N6 a theme loop if dark is wanted in the automatic check. **Resolution by the Product manager (same session):** all five objections accepted, checked against the code, and `criteria.md` reworded: `SC-F-10` (a second **pointer** click, from the press until the card's write calls have returned; the keyboard double press is as today and outside the criterion) · `SC-F-25` (Given limited to a form showing the controller's values exactly; the rounded case goes to `Q-09`) · `SC-N-02` (coordinates under `tools/card-preview/` already in the repository at `712b71a` or a public landmark's, listed in the review) · `SC-N-04` (QA's sampling wording) · `SC-N-08` (« and dark » dropped, dark is in `SC-N-06`); notes applied to `SC-F-07`, `SC-F-27`, `SC-F-32`. **Round 2** (QA resumed on the 8 changed criteria): `SC-F-25`, `SC-N-02`, `SC-N-04`, `SC-N-08`, `SC-F-07`, `SC-F-27`, `SC-F-32` `confirmed`; `SC-F-10` had one more objection (the busy class comes off when the write calls return, about 150 ms, before the echo at 700 ms, so « before the echo » was false), accepted and reworded; **round 3:** `SC-F-10` `confirmed`. Result: 45 of 45 `active` criteria `confirmed 2026-12-05`, none `pending QA` (`FW-REF-CRITERIA-004`) |

## Question `Q-09`: « Enter » on an untouched form that shows a rounded value, 2026-12-05

| Field | Value |
|---|---|
| id | `Q-09` |
| Asking role | Product manager, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session f60dfbab-073a-41fb-a1a1-69d1d7239727 |
| Addressee | Human owner (`FW-QST-003` (a): intent behind an ambiguous behaviour; raised by QA's answer to `Q-08`, objection O3) |
| Phase | `FW-REF-CRITERIA` |
| Date | 2026-12-05 |
| Question | The controller holds a latitude with more than two decimals (48.8566, as an automation can set it). The form shows 48.86 and, untouched, has no Save button (`SC-F-06`). If the owner presses « Enter » in a field, should the card (1) save the rounded values as it does today, and toast « Position saved », or (2) say « Nothing changed » and write nothing? |
| Context | `criteria.md` `SC-F-06`, `SC-F-25`; `design.md` § 2, § 5; `NG-2` (how the position is saved does not change). Today `_savePos` compares what the form holds (48.86) with the controller's raw value (48.8566) and writes it; the button's visibility compares at 0.01° (`design.md` § 2) |
| Options | (1, recommended) Save as today: `NG-2` holds, the case is rare, and writing 48.86 moves the position by about 30 m. (2) « Nothing changed » and no write: consistent with the missing button, but it changes what the save compares, against `NG-2`, and is a scope amendment |
| Recommended answer | Option 1 |
| Blocking | no |
| Provisional assumption | Option 1: `SC-F-25` is limited to a form that shows the controller's values exactly, and the rounded case is not specified |
| Status | `answered` |
| Routed to | human owner |
| Answer / answered by / date | Human owner (David Terranova), 2026-12-05, chat message, verbatim: « following your recommandations ». Recorded as option 1, the recommended one, for this Question, by Product manager, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session f60dfbab-073a-41fb-a1a1-69d1d7239727 (the message names no Question: it was sent after the exit Handoff `H-04` listed `Q-01`–`Q-05` and `Q-09` as open, each with its recommended option first; see `D-05`) |

---

## Decision `D-04`: `G-SCOPE` does not apply (class XS), 2026-12-05

| Field | Value |
|---|---|
| Kind | `routing` |
| Decided by | Product manager, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session f60dfbab-073a-41fb-a1a1-69d1d7239727 |
| Statement | `G-SCOPE` does not apply to this item: its complexity class is `XS` (provisional, `item.md`). For classes XS and S the gate is not required (`FW-CPX-004`: « `G-SCOPE`: merged into `G-RELEASE` » for XS; `FW-CPX-005`). The combined refinement document (`product.md`, `design.md`, `criteria.md`) is approved with the plan, the change and the release at `G-RELEASE` (`FW-CPX-010`). No `G-SCOPE` Request is written (`AG-PM-101` applies to classes M and L). The card therefore waits in the `G-SCOPE` column only for the human's `APPROVE G-SCOPE (not applicable, class XS)` (harness-common §6) |
| Rationale | The step instruction: « for XS and S, write a Decision that `G-SCOPE` does not apply ». Class evaluation: `product.md` § 8 (L1–L5 false; X1 an estimate, X2, X3 true). Classes only rise (`FW-CPX-003`): the Architect re-evaluates at `FW-REF-TECH` and `FW-REF-PLAN`. **If the class rises**, `FW-CPX-007` applies and the human is asked for the gate that the new class requires. **Why it may rise:** QA's needs `N1`–`N6` (`Q-08`) for the card preview (scripted steps in `shoot.mjs --check`, new scenarios, a per-scenario Home Assistant config, failure modes in the stand-in, a call and toast record) are test tooling, which counts toward `P-XS-SIZE` (50 lines) unless it is a fixture; with the card change itself (about 35 to 50 lines, `Q-07`) the total is likely over 50, which makes the class `S` (`X1` false). The Product manager does not lower or raise the class here (`AG-PM-105`): it flags the point |
| Artifacts affected | none |

---

## Handoff `H-04`: exit of `FW-REF-CRITERIA`, 2026-12-05

| Field | Value |
|---|---|
| Phase | `FW-REF-CRITERIA` |
| Role and instance | Product manager, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session f60dfbab-073a-41fb-a1a1-69d1d7239727 (about 25 tool calls, 1 consultation subagent resumed 3 times; Kandev does not meter turns) |
| Date | 2026-12-05 |
| Reason | `exit` |
| Transition | `FW-REF-CRITERIA` → the `G-SCOPE` column, where the human sends `APPROVE G-SCOPE (not applicable, class XS)` (`D-04`); then `FW-REF-TECH` (Architect) |
| Work done | `criteria.md` version 1, `ready`: 32 functional criteria `SC-F-01`–`SC-F-32` and 13 non-functional `SC-N-01`–`SC-N-13`, two categories « not applicable » with reasons (performance, observability), the `security-sensitive` classification with surfaces (a)–(l), a scenario coverage table. 18 `must` (`SC-F-01`, `03`, `04`, `05`, `06`, `08`, `10`, `11`, `12`, `16`; `SC-N-01`, `02`, `05`, `06`, `08`, `09`, `10`, `13`), the rest `should`. QA's verifiability answer `Q-08` (3 rounds, 5 objections accepted and reworded). New Question `Q-09` (non-blocking). `D-04` |
| Exit criteria | `FW-REF-CRITERIA-001` met: every section and field complete, `criteria.md` §1, §2, §2.1, §3 (checked by opening the file: every row has the 9 fields). `-002` met: § 4 coverage table lists `SCN-01`–`SCN-14` each with at least one criterion; every criterion has a source. `-003` met: each of the ten categories has a criterion or a reason (§ 2, § 2.1, § 4 last paragraph). `-004` met: `Q-08`, `answered`; 45 of 45 `active` criteria read `confirmed 2026-12-05` in `criteria.md`, none `pending QA`. `-005` met: § 3, `security-sensitive: no`, surfaces (a)–(l) with evidence; « yes » does not hold, so no Security analyst Question is required. `-006` met: `product.md` `ready`, `design.md` `ready` (`H-02`, `H-03`). `-007` met: no Question whose answer belongs in `ART-CRITERIA` is `open` and blocking (`Q-01`–`Q-05`, `Q-09` are non-blocking and open; `Q-06`–`Q-08` answered). `-008` met: 18 `must` criteria. `-009` met: `criteria.md` status `ready`. `FW-REF-CRITERIA-101`: no criterion prescribes an implementation (checked: each names an observable; `SC-N-12` names no technique). `-102`: every pass condition names an observation or a checklist. `-103`: every criterion cites a scenario, a flow, a non-functional category or a brief constraint |
| Open Questions | `Q-01`–`Q-05` and `Q-09` to the human owner, all non-blocking, carried to `G-RELEASE` with their provisional assumptions `A-1`–`A-5` (`product.md` § 7). Criteria that depend on them name them in `Depends on`: `A-1` (many), `A-2` (`SC-F-12`, `13`, `14`), `A-3` (`SC-F-09`, `19`), `A-4` (`SC-F-30`); `Q-09` limits `SC-F-25`. A different answer amends those criteria by `D-AMEND-SCOPE` |
| Known issues | For the **Architect** (`FW-REF-TECH`, `FW-REF-PLAN`): (1) **Size and class.** The preview needs (QA's `N1`–`N6`, `Q-08`) are likely to take the item over `P-XS-SIZE`, so the class may become `S` (`D-04`). (2) **« Enter »**: the form has four text fields and, once the button is absent, no submit button: implicit submission is not guaranteed even in Chromium, so « Enter » must be handled explicitly (`SC-F-24`–`SC-F-26`); Safari and the Home Assistant apps are the owner's on-device step (`SC-F-27`). (3) **`SC-F-25` and `Q-09`**: today `_savePos` compares the form's rounded value with the controller's raw one, so « Enter » on an untouched form showing 48.8566 would save 48.86; the criterion is limited to exact values pending the human's answer. (4) **`SC-F-10`**: only the pointer is blocked while busy; the keyboard double press is as today and outside the criterion; the busy class comes off when the write calls return, before the echo. (5) **`SC-N-04`** (focus): the sampling method of the pass condition is QA's; the focus must move before the button goes. (6) **`SC-N-11`** asks that the card-preview run fail when the button's presence is wrong in four states, which needs `N1`. (7) `SC-N-06` needs the Save-shown state captured in 12 combinations, which needs the `N2` scenarios. (8) `EXT-REFINEMENT`: no new text, entity or state code (`SC-N-05`, `SC-N-10`). For the **human owner**: the harness path in the task prompt does not exist and the copy at `/Users/davidterranova/Developer/ai-harness` was read (`H-01`); nothing was run in this phase: QA's procedures come from reading the preview tooling (the Playwright image is not on this machine), so the first run happens in `FW-PROG-TEST` |
| Location and revision of work in progress | Branch `feat/FT-001-position-save-only-when-changed` from `main` `712b71a`; `items/FT-001/` committed as `docs(items): FT-001 criteria`. No scratch line; the QA subagent has finished and made no commit; no process, environment or resource started |
| Next action | The human sends `APPROVE G-SCOPE (not applicable, class XS)` in the `G-SCOPE` column; the harness then moves the card to `FW-REF-TECH` (Architect) |

---

## Decision `D-05`: the human's answer to the open Questions, 2026-12-05

| Field | Value |
|---|---|
| Kind | `answer` (to `Q-01`–`Q-05` and `Q-09`) |
| Decided by | David Terranova, human owner, in a chat message after `H-04`: « following your recommandations » (verbatim). Recorded by: Product manager, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session f60dfbab-073a-41fb-a1a1-69d1d7239727 |
| Statement | Read as option 1 (the recommended one) of each open Question: `Q-01` « changed » = the form equals the controller's values (`A-1`); `Q-02` an invalid or empty value shows the button (`A-2`); `Q-03` the preset zone of a controller with no position counts as a change (`A-3`); `Q-04` the controller's own page changes too (`A-4`); `Q-05` the creation of the task is the `G-INTAKE` `promote` (`D-01` stands) and the reading of the brief in `D-02` and `A-5` is confirmed; `Q-09` « Enter » on an untouched form that shows a rounded value saves as today (`NG-2`), and `SC-F-25` stays limited to a form that shows the controller's values exactly. Not covered: the harness path in `H-01` known issue (1), which was not put as a Question |
| Rationale | The Questions each carried a recommended option; « following your recommendations » picks them. If the human meant otherwise for one, it is a new answer and a scope amendment (`AG-PM-103`) |
| Artifacts affected | none changed. `A-1`–`A-5` of [product.md](product.md) § 7 are now confirmed by the human rather than provisional, and the criteria that name them in `Depends on` (`A-1`–`A-4`, `Q-09`) hold as written. No text of `product.md`, `design.md` or `criteria.md` is changed by this Decision, so no amendment is needed |

---

## Decision `D-06`: the owner validates the mocks, 2026-12-05

| Field | Value |
|---|---|
| Kind | `answer` (validation of the mocks of `items/FT-001/mocks/`, commit `114611a`) |
| Decided by | David Terranova, human owner, in a chat message after `H-04`, `D-05` and the mocks: « I agree with the changes, let's move forward » (verbatim). Recorded by: Product manager, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session f60dfbab-073a-41fb-a1a1-69d1d7239727 |
| Statement | The owner has seen the mocks (the real card at `main` `712b71a`, today and proposed, state by state, and the live card) and agrees with the behaviour they show: the Position « Save » button is shown only while the form differs from the controller (`design.md` § 2, § 4). No change to `product.md`, `design.md` or `criteria.md` is asked |
| Not covered | The message is **not** the `APPROVE G-SCOPE (not applicable, class XS)` that `D-04` and `H-04` name as the next action, and it is not an approval of `G-RELEASE`. For class XS, `G-SCOPE` has nothing to approve (`D-04`), and `item.md` has no open gate to clear. Moving the card out of the `G-SCOPE` column is the owner's or the harness's act (harness-common §4, §6), not this role's. Questions `Q-01`–`Q-05`, `Q-09` were answered by `D-05` |
| Artifacts affected | none |

---

## Handoff `H-05`: `FW-REV-ACCEPT` not started, entry criteria not met, 2026-12-05

| Field | Value |
|---|---|
| Phase | `FW-REV-ACCEPT` (feature acceptance) |
| Role and instance | QA, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session 7761fd89-5b31-44da-84d4-69f9f7dc7e27 (about 6 tool calls; Kandev does not meter turns) |
| Date | 2026-12-05 |
| Reason | `interruption` (entry criteria not met; `AG-COMMON-505`-type wrong-column stop, not a failure of the item) |
| Transition | none. `step_complete_kandev` was **not** called; the card stays in its column |
| Work done | Entry check only. The phase requires every increment `integrated` or `cancelled` in `plan.md`. Result: **not met**. (1) `items/FT-001/plan.md` does not exist (`ls items/FT-001`: `brief.md criteria.md design.md item.md journal.md mocks product.md`). (2) `item.md` `increments`: « none (before `FW-REF-PLAN`) ». (3) No `design`-phase `rfc.md`, no `change-INC-nn.md`, no `test-INC-nn.md`, no `review-*` and no `trace.md`. (4) `git diff main --stat` outside `items/` is empty: `piscine-card.js` and the controller's page are unchanged, so nothing exists to accept. (5) The journal's last entries are `H-04` (exit of `FW-REF-CRITERIA`), `D-05` and `D-06`; `FW-REF-TECH`, `FW-REF-PLAN`, `FW-PROG-IMPL`, `FW-PROG-TEST` and the `FW-REV-*` reviews have not run. `ART-ACCEPT` (`accept.md`), the final `ART-TRACE` and the `G-RELEASE` Request were therefore **not** produced: there is no integrated whole to check the 45 criteria against, and the Product manager and Security analyst subagents were not run |
| Exit criteria | `FW-REV-ACCEPT-001` to `-008`: not evaluated (phase not entered) |
| Open Questions | none new. `Q-01`–`Q-05`, `Q-09` were answered by `D-05` |
| Known issues | The card sits in `FW-REV-ACCEPT` although the item is at the end of refinement. `D-06` notes that the human's « let's move forward » is not the `APPROVE G-SCOPE (not applicable, class XS)` of `D-04`/`H-04`. Harness path in the task prompt (`/Users/davidterranova/Documents/development/personnal/ai-harness`) still does not exist; the copy at `/Users/davidterranova/Developer/ai-harness` was read (`H-01`) |
| Location and revision of work in progress | Branch `feat/FT-001-position-save-only-when-changed`, this entry committed as `docs(items): FT-001 QA handoff, acceptance entry criteria not met`. Nothing else changed; no process, environment or resource started |
| Next action | **Human owner:** drag the card back to the first unfinished column, `FW-REF-TECH` (Architect), after `APPROVE G-SCOPE (not applicable, class XS)` if the gate column is still pending. Loop-back: none of `LB-*` applies, this is a mis-placed card, not a rejection. The sequence then runs `FW-REF-TECH` → `FW-REF-PLAN` (plan, `G-PLAN` at class XS merged into `G-RELEASE`) → `FW-PROG-IMPL` → `FW-PROG-TEST` → `FW-REV-*` → `FW-REV-ACCEPT`. QA re-enters here once `plan.md` shows every increment `integrated` or `cancelled` |

---

## Handoff `H-06`: `FW-RFR` exit and `FW-REL` not started, entry criteria not met, 2026-12-06

| Field | Value |
|---|---|
| Phase | `FW-RFR` exit and `FW-REL` (release) |
| Role and instance | Code writer, Kandev task 7b3acd6e-f8c2-4974-8e53-f1083272bbac, session b65f9473-4038-443c-bb17-ee6039abd3fd (about 4 tool calls; Kandev does not meter turns) |
| Date | 2026-12-06 |
| Reason | `interruption` (entry criteria not met; a wrong-column stop, not a failure of the item) |
| Transition | none. `step_complete_kandev` was **not** called; the card stays in its column |
| Work done | Entry check only, nothing merged, nothing pushed, no `closure.md` written. (1) The step's first message is the step instruction alone: there is **no** `APPROVE G-RELEASE` message and no trunk-merge approval (`BC-INB-002`), so there is no G-RELEASE decision to record (harness-common §6) and `FW-REL-101` forbids any integration into `main`. (2) `FW-RFR-001`/`-002` cannot be checked: there is no RC revision. `git diff main --stat` outside `items/` is empty (`piscine-card.js` and the controller's page are unchanged); `items/FT-001/` holds `brief.md`, `criteria.md`, `design.md`, `item.md`, `journal.md`, `mocks/`, `product.md` only. (3) No `plan.md`, `rfc.md`, `change-INC-nn.md`, `test-INC-nn.md`, `review-*`, `trace.md` or `accept.md`; `item.md` `increments` is « none (before `FW-REF-PLAN`) ». (4) No `G-RELEASE` Request `RQ-nn` exists and `item.md` shows no open gate. (5) The journal's last entries are `H-04` (exit of `FW-REF-CRITERIA`), `D-05`, `D-06` and `H-05` (the same mis-placement at `FW-REV-ACCEPT`). `FW-REF-TECH`, `FW-REF-PLAN`, `FW-PROG-IMPL`, `FW-PROG-TEST` and the `FW-REV-*` reviews have not run |
| Exit criteria | `FW-REL-001` to `-006`: not evaluated (phase not entered); nothing to release, no follow-ups to create |
| Open Questions | none new; `Q-01`–`Q-05`, `Q-09` were answered by `D-05` |
| Known issues | This is the second mis-placed card (`H-05` was `FW-REV-ACCEPT`). The task prompt's harness path `/Users/davidterranova/Documents/development/personnal/ai-harness` still does not exist; `/Users/davidterranova/Developer/ai-harness` holds the specifications (`H-01`). The role card was not at the prompt's path either, and nothing in this entry depended on it |
| Location and revision of work in progress | Branch `feat/FT-001-position-save-only-when-changed`, this entry committed as `docs(items): FT-001 Code writer handoff, release entry criteria not met`; `main` untouched; no process, environment or resource started |
| Next action | **Human owner:** drag the card to the first unfinished column, `FW-REF-TECH` (Architect), after `APPROVE G-SCOPE (not applicable, class XS)` if that gate column is still pending. Loop-back: none of `LB-*` applies, this is a mis-placed card. The sequence runs `FW-REF-TECH` → `FW-REF-PLAN` → `FW-PROG-IMPL` (Code writer) → `FW-PROG-TEST` → `FW-REV-*` → `FW-REV-ACCEPT` → `G-RELEASE`. The Code writer re-enters at `FW-REL` only with `APPROVE G-RELEASE` naming the RC revision, and merges to `main` only if that message approves the trunk merge explicitly |
