# Status — ORIGINAL CITY FIDELITY

Stages 1–3 each pass **6/6 recorded**. Default-clock scores are **6/6, 5/6, 4/6**. The milestone and monthly gift re-arm sweeps agree on all 89 checkpoint outcomes in each mode: **89/89 recorded and 80/89 default**. Default-clock zoom2 first differs at N=32 and zoom3 differs at N=400. The guest clock includes startup and UI execution absent from port state.

Stage 4 requires a match at **N = 2000, 4000, 6000, 8000, 9792**. At N=2000, **5/6 recorded and 4/6 default** match. The full Stage 4 score is pending. Available recorded results give a provisional upper bound of **2/6**, subject to repeat verification:
- zoom1 first fails a checkpoint at N=9792 on labor statistics.
- zoom2 matches at N=1632, 1704 and 2000 after the crop reset and monthly gift re-arm. N=2000 repeats byte for byte. The N=4000 replay stops at N=2218 on type-24 supplier arrival.
- zoom3 matches at N=1630 and differs at N=2000 in random and figure state.
- xiang1 matches through N=4000. Four labor fields differ at N=6000, 8000 and 9792. xiang2 and xiang3 match at N=2000.

Release progress gates pass **6/6 at N=1000 and N=9792** after porting the returning farmer’s deposit and cart dispatch. Release playback and focused tests pass.

## Next divergence

Bisect zoom3 between N=1630 and N=2000, starting at N=1815. At N=2000 the original has consumed 24 additional random draws. Locate the first differing write before attributing it to pheasant movement or formation updates.

## Open hypotheses

- `market-goods-first-category`, `market-goods-companion-credit`: category-1 demand and 100-unit companion credit follow 546440/5468A0 and the existing food path; verify the request list, shipment and Market callback in the EXE.
- `crop-hold-road-exit-stable`: reuse the initial 4BA6F0 adjacent-road selection for farmer-triggered cart dispatch; verify after road or network changes. Missing exit context still refuses.
- `stall-food-two-category-split`: 400/500 requests yield two 200-unit foods; verify other grades and imbalanced stocks.
- `dialog-choice-policy`, `dialog-ok-no-state-effect`, `dialog-tribute-queue-index`, `gift-emissary-ui-manager`: the xiang1 N=4000 log confirms OK at N=2302 (message 224). Trace the callback effects of this and the other late notices, plus additional queue shapes.
- `monthly-gift-rearm`, `monthly-unbound-event-manager`: the EXE re-arms completed repeatable type-26 records and initializes their ranges; the preceding event pass and callers without records retain scoped fallbacks. Verify other event kinds and the re-armed state against an instrumented rollover.
- `seasonal-health-no-outbreak`: N=867 probes draw and return false; trace outbreak and cached metric.
- `harvest-yield-host-rounding`, `harvest-festival-static`: observed yields and saved festival mode match; verify x87 boundaries and transitions.
- `scene-original-callback-aggregate`, `pheasant-herd-late-timeline`: cited scene callbacks and herd trace explain observed prefixes; verify later EXE timelines.
- Further primary-path hypotheses, evidence and verification: [SAV.md](docs/SAV.md#open-primary-path-hypotheses).
