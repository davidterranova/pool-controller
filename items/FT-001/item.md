# `ART-ITEM` FT-001

| Field | Value |
|---|---|
| `id` | `FT-001` (shown on a shared board as `ESP-SW/FT-001`; the first item of this project, `items/` did not exist) |
| `title` | Show the Position « Enregistrer » button only when the position changed |
| `type` | `feature` |
| `human owner` | David Terranova (`davidterranova`), `P-DEFAULT-OWNER` of the Project Context |
| `priority` | not set by the human. Kandev shows `medium`; the project scale is `P1`–`P4`. Recorded as `P3` (a wrong display, Project Context §2.2 guide) for ordering only; the human owner changes it |
| `column` | In Refinement (Kandev's; the harness's to set) |
| `active sub-phases` | `FW-REF-PRODUCT` exited (`H-02`); `FW-REF-DESIGN` exited (`H-03`); `FW-REF-CRITERIA` exited (`H-04`) of [journal.md](journal.md); none claimed after the exit |
| `labels` | none set by this role (`BC-ENF-002`) |
| `complexity class` | `XS`, `provisional`. Triggers evaluated: L1 to L5 false; X1 true (estimate, under `P-XS-SIZE`), X2 true, X3 true; S1 to S3, S5, S6 true. Details in [product.md](product.md) Classification |
| `user-facing` | yes (a control of the card and the controller's page appears and disappears) |
| `security-sensitive` | no, confirmed by `FW-REF-CRITERIA` (2026-12-05): surfaces (a) to (l) evaluated false, with the evidence in [criteria.md](criteria.md) § 3 (and [product.md](product.md) § 8). No Security analyst consultation required |
| `claims` | `FW-REF-PRODUCT`: Product manager, Kandev task `7b3acd6e-f8c2-4974-8e53-f1083272bbac`, session `97e832b4-1769-4793-a4d0-2fda80040207`, 2026-12-05 (released by `H-02`) · `FW-REF-DESIGN`: Designer, same task, session `c914dfe4-d81e-469c-adfc-9de02b651731`, 2026-12-05 (released by `H-03`) · `FW-REF-CRITERIA`: Product manager, same task, session `f60dfbab-073a-41fb-a1a1-69d1d7239727`, 2026-12-05 (released by `H-04`) |
| `artifact index` | `ART-BRIEF`: [brief.md](brief.md), version 1, `draft` · `ART-JOURNAL`: [journal.md](journal.md), append-only · `ART-PRODUCT`: [product.md](product.md), version 1, `ready` · `ART-DESIGN`: [design.md](design.md), version 2, `ready`, based on `ART-PRODUCT` version 1 · `ART-CRITERIA`: [criteria.md](criteria.md), version 1, `ready`, based on `ART-PRODUCT` version 1 and `ART-DESIGN` version 2; 45 criteria, Verifiability `confirmed` by QA (`Q-08`) |
| `open gate` | none. `G-SCOPE` does not apply to class XS (`FW-CPX-004`, `D-04`); the human sends `APPROVE G-SCOPE (not applicable, class XS)` in the `G-SCOPE` column. The combined refinement document is approved at `G-RELEASE` (`FW-CPX-010`) |
| `increments` | none (before `FW-REF-PLAN`) |
| `links` | Overlapping open items: none found (board `Harness · Feature` lists this task only; `items/` empty; `gh pr list --state open` shows only #83, the S3 touch panel draft, which does not cover these scenarios). Depends on: none. The card's Position form comes from earlier work: `docs/plans/i18n.md` (texts) and the controller's sub-tabs (#102), which this item does not change |
| `harness version` | Started under: specifications Draft v2 (`$HARNESS` at `c595ed5`). Runs under: the same. The Project Context and role cards were read from `/Users/davidterranova/Developer/ai-harness` because the path named in the task prompt does not exist (see `H-01`) |
| `response window` | project default |
| `resolution` | — |
