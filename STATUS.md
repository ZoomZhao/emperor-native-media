# Status — ORIGINAL CITY FIDELITY

Stages 1–3 each pass **6/6 recorded**. Default-clock scores are **6/6, 5/6, 4/6**. The kiln-reservation sweep preserves all 178 prior checkpoint outcomes: **89/89 recorded and 80/89 default**. Default-clock zoom2 first differs at N=32 and zoom3 differs at N=400. The guest clock includes startup and UI execution absent from port state.

Stage 4 requires a match at **N = 2000, 4000, 6000, 8000, 9792**. At N=2000 the score is **6/6 recorded and 4/6 default**, up from 5/6 recorded. The zoom3 default corpus replay differed in farmer variants. At N=4000 the score is **6/6 recorded and 5/6 default**. At N=6000, **5/5 available recorded and 4/5 available default** match; at N=8000, **5/5 available in both modes** match. Zoom2 is missing at both. Stage 4 has **4/6 confirmed recorded** with zoom2 and zoom3 incomplete, and **4/6 default**; repeat verification of later references is pending.
- zoom1 N=9792 now matches in both modes after the annual statistics fix; repeat verification of that reference is pending.
- zoom2 matches recorded at N=1632, 1704, 2000, 2021, 2217, 3000 and 4000. The new intermediate probes have matching input prefixes; repeat/probe/load SAV reproduction remains pending. N=3000 default differs in one farmer variant; N=4000 default matched in one run. Later checkpoints are pending.
- zoom3 matches at N=2000, 4000 and 6000 recorded; N=4000 and 6000 default differ in farmer variants. N=8000 baseline refused at update 7134 on projectile slot 1350. A candidate skips the selected neutral category-2 type-29 figure; N=8000 now matches in both modes. All available Stage 4 candidate checkpoint outcomes are preserved. The N=6000/8000 references still need repeat verification.
- xiang1 now matches N=4000, 5000, 6000, 8000 and 9792 in both modes after binding the annual statistics flag. N=5000, 6000, 8000 and 9792 repeat verification is pending. xiang2 matches N=4000, 6000, 8000 and 9792 in both modes with the candidate. Xiang3 matches all five Stage 4 checkpoints in both modes. Xiang2 N=9792 baseline differed only on pending statistics in both modes; later reference repeat verification remains pending.

Release progress gates pass **6/6 at N=1000 and N=9792** with the annual statistics fix. Release playback and focused tests pass; all 178 prior checkpoint outcomes are preserved.

## Next divergence

The next recorded-input divergence is not yet observed: candidate zoom3 N=8000 matches, xiang3 N=8000 also matches recorded, and zoom2 has no reference beyond N=4000. Zoom3 projectile 1350 selected type-29 slot 1377 in cell 26765; EXE 5E6326 checks relation and 59A3B0 animal range, supporting a zero-relation skip. N=6000 scored figure owner, target and cell fields agree; trace the original N=7134 state when the occupied emulator slot permits. Xiang1 N=5000 reference, repeat, probe and load SAVs, inputs and 503 guest-clock samples match. Candidate Release playback, focused figures, N=1000/N=9792 gates, and all 178 prior pass/mismatch outcomes and available Stage 4 checkpoint outcomes are preserved.

## Open hypotheses

- `station-import-resource-19`: the N=2021 EXE allocation and N=2217 withdrawal support using the existing unique-warehouse source search for resource 19. Verify other source sets and network modes.
- `stall-supplier-trade-stock-status`: 544190/592AF0 reads station stock for status 2; N=4000 agrees with this scoped rule. Trace the original status write and unavailable-resource cases.
- `market-goods-first-category`, `market-goods-companion-credit`: category-1 demand and 100-unit companion credit follow 546440/5468A0 and the existing food path; verify the request list, shipment and Market callback in the EXE.
- `crop-hold-road-exit-stable`: reuse the initial 4BA6F0 adjacent-road selection for farmer-triggered cart dispatch; verify after road or network changes. Missing exit context still refuses.
- `stall-food-two-category-split`: 400/500 requests yield two 200-unit foods; verify other grades and imbalanced stocks.
- `dialog-choice-policy`, `dialog-ok-no-state-effect`, `dialog-tribute-queue-index`, `gift-emissary-ui-manager`: the xiang1 N=4000 log confirms OK at N=2302 (message 224). Trace the callback effects of this and the other late notices, plus additional queue shapes.
- `monthly-gift-rearm`, `monthly-unbound-event-manager`: the EXE re-arms completed repeatable type-26 records and initializes their ranges; the preceding event pass and callers without records retain scoped fallbacks. Verify other event kinds and the re-armed state against an instrumented rollover.
- `monthly-kiln-reservations`: `4AC78F → 4EB850` rebuilds incoming reservations; the port handles type-43 kilns and retains other target classes. Verify the virtual predicates and additional reservation shapes.
- `seasonal-health-no-outbreak`: N=867 probes draw and return false; trace outbreak and cached metric.
- `harvest-yield-host-rounding`, `harvest-festival-static`: observed yields and saved festival mode match; verify x87 boundaries and transitions.
- `scene-original-callback-aggregate`, `pheasant-herd-late-timeline`: cited scene callbacks and herd trace explain observed prefixes; verify later EXE timelines.
- Further primary-path hypotheses, evidence and verification: [SAV.md](docs/SAV.md#open-primary-path-hypotheses).
