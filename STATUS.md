# Status — ORIGINAL CITY FIDELITY

Stages 1–3: **6/6 recorded** each; default **6/6, 5/6, 4/6**. All checkpoints in a stage must match. The gate-restoring commit passed 89/89 recorded and 81/89 default references (WIP: 80/89, main: 83/89 default); the current event candidate needs rescore. Labeled dialog and Market probes reproduce older references.

Stage 4: **N = 2000, 4000, 6000, 8000, 9792**; all checkpoints must match. Score pending (at most 4/6): zoom1 N=9792 mismatches labor statistics; zoom2 N=2000 matches recorded and mismatches default (reference repeat pending); zoom3 N=1630 matches and N=2000 mismatches (24 random draws and formation/figure state); all xiang saves pass N=2000 recorded, later xiang checkpoints pending. Zoom1 N=2000 repeat/probe/load SAVs and inputs match.

Release gates: **6/6 at N=1000 and N=9792** with the event candidate. Release playback and focused tests pass. The preceding gate fix scored 89/89 recorded and 81/89 default; the event-candidate rescore is in progress.

## Current blocker

Before the latest reset, zoom3 N=1630 matched after a two-food Market pickup fix (546590–5C9); N=2000 still mismatches. Zoom2 N=1631 matched; at N=1632 the 4C173C crop reset and 4C1759–5D linked-figure writes are fixed from a byte-identical probe. Recorded N=1632 and N=1704 now match every scored field: re-arming completed repeatable type-26 record 7 consumes the 498F72/499227/499244 draws. Record 7 matches all 268 bytes at N=1632. N=2000 matches recorded, mismatches default; reference repeat is pending. Zoom3 N=1630 matches and N=2000 mismatches; the first observed divergence lies between them. The farmer deposit 4C2E97–4C2FA7 now dispatches a cart at 400; recorded zoom2 N=1704 reaches its checkpoint but mismatches. The original probe stopped at N=1260 to keep the two-emulator limit; resume it when a slot is free. Goods-stall pickup at 4E3C70 is modeled for category 1. The multi-hold virtual 4C4EE0 binds the five bays; the storage-scan filter clears its induced Mill refusal at N=4672. Zoom3 N=7512 is cleared by the zero-relation branch. New zoom3 N=3086 and xiang3 N=1269 notices were acknowledged and logged; xiang1 N=2302 notice policy added but unverified. Verify callback effects. Earlier fixes cover farmer return/deposit (4C2BCA/4C2E97/4CCB37) and Music School service 96→32 (48B710–72A).

## Open hypotheses

- `market-goods-first-category`, `market-goods-companion-credit`: category-1 demand and 100-unit companion credit follow 546440/5468A0 and the existing food path; verify the request list, shipment and Market callback in the EXE.
- `crop-hold-road-exit-stable`: reuse the initial 4BA6F0 adjacent-road selection for farmer-triggered cart dispatch; verify after road or network changes. Missing exit context still refuses.
- `stall-food-two-category-split`: 400/500 requests yield two 200-unit foods; verify other grades and imbalanced stocks.
- `dialog-choice-policy`, `dialog-ok-no-state-effect`, `dialog-tribute-queue-index`, `gift-emissary-ui-manager`: observed probes/ledgers support earlier choices; trace zoom3 N=3086, xiang3 N=1269, xiang1 N=2302 acknowledgments and other callbacks/queues.
- `monthly-gift-rearm`, `monthly-unbound-event-manager`: the EXE re-arms completed repeatable type-26 records and initializes their ranges; the preceding event pass and callers without records retain scoped fallbacks. Verify other event kinds and the re-armed state against an instrumented rollover.
- `seasonal-health-no-outbreak`: N=867 probes draw and return false; trace outbreak and cached metric.
- `harvest-yield-host-rounding`, `harvest-festival-static`: observed yields and saved festival mode match; verify x87 boundaries and transitions.
- `scene-original-callback-aggregate`, `pheasant-herd-late-timeline`: cited scene callbacks and herd trace explain observed prefixes; verify later EXE timelines.
- Further primary-path hypotheses, evidence and verification: [SAV.md](docs/SAV.md#open-primary-path-hypotheses).
