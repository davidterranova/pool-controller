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
| Status | `open` |
| Routed to | human owner |
| Answer / answered by / date | — |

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
| Status | `open` |
| Routed to | human owner |
| Answer / answered by / date | — |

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
| Status | `open` |
| Routed to | human owner |
| Answer / answered by / date | — |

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
| Status | `open` |
| Routed to | human owner |
| Answer / answered by / date | — |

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
| Status | `open` |
| Routed to | human owner |
| Answer / answered by / date | — |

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
