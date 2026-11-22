# Status — ORIGINAL CITY FIDELITY

Stages 1–3: **6/6 recorded** each; default **6/6, 5/6, 4/6**. All checkpoints in a stage must match. The event re-arm passes **89/89 recorded, 80/89 default** references (gate-only: 81/89; WIP: 80/89; main: 83/89 default). Labeled dialog and Market probes reproduce older references.

Stage 4: **N = 2000, 4000, 6000, 8000, 9792**; all checkpoints must match. Score pending (provisionally at most 2/6; failing references need repeat confirmation): zoom1 N=9792 mismatches labor statistics; zoom2 N=2000 matches recorded and mismatches default (repeat verified), but provisional N=4000 recorded replay refuses at N=2218 (type-24 supplier arrival 4CC8AA/4C2DC0); zoom3 N=1630 matches and N=2000 mismatches (24 random draws and formation/figure state); all xiang saves pass N=2000 recorded; xiang1 N=4000 also passes, but provisional N=6000 mismatches labor sampling; later xiang checkpoints are pending. Zoom1 N=2000 repeat/probe/load SAVs and inputs match.

Release gates: **6/6 at N=1000 and N=9792** with the event candidate. Release playback and focused tests pass.

## Current blocker

Zoom3 matches at N=1630 and mismatches at N=2000: the first observed divergence lies between them. At N=2000 the original random state is 24 draws ahead of the port; figure allocations and a pheasant state also differ; these are downstream symptoms, not a proven first write. Bisect with a canonical recorded-input reference once an emulator slot is free. Two other Stage 4 reference runs currently occupy the two allowed slots. Zoom2 N=1632 and N=1704 match all scored fields after the crop reset (4C173C/4C1759–5D) and type-26 gift re-arm (4923A0; draws 498F72/499227/499244); N=2000 also matches recorded and its reference repeat is verified. Zoom1 N=9792 mismatches labor statistics. Late notice callback effects remain unverified.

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
