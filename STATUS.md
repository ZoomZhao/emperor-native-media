# Status — ORIGINAL CITY FIDELITY

Stage 1/2: **59/59 recorded**, **56/59 default** in the latest run; zoom2
N = 32, 50 and 100 vary with the unrecorded clock. Stage 3 baseline: **0/6**.

- zoom1, xiang3: match through N = 800.
- zoom2: N = 685 matches, N = 700 differs; zoom3: N = 669 matches, N = 700 differs.
- xiang1: N = 700 matches with a flame clock hypothesis; N = 800 differs.
- xiang2: N = 102 differs after an unmodeled player Accept choice.

Zoom3 uses four Market clocks observed through N = 638. Release 1,000-update
gate: **6/6**. Full-year gate was **6/6** before the latest fix; rerun and
playback are in progress. The figure-scene expectation awaits a user decision.

## Current blocker and next step

Both earlier full-year refusals are closed by the hypotheses below.
Type 35 dispatches to `0x4C8BD1`, which decrements shrine data+5C and leaves
its primary link; zoom2 N = 685 now matches. The original's extra trader
appears at N = 696. Score zoom3 N = 685 and find the first remaining write.

## Open hypotheses

- `house6-road-virtual`: type 6 shares type 7's road virtual; the house at
  `(32,38)` downgraded in place. Trace `0x4BA580`/`0x4BA370` to verify.
- `trader-export-limit-no-candidate`: a trader at its per-resource sale limit
  has no export candidate. Trace `0x5DE6A0` at the N = 9553 refusal.
- `flame-speed3-clock-eligible`: speed-3 flames advance on each update;
  original flag was set at N = 638–643. Trace flag timing over longer runs.
- `farmer-host-clock-elapsed`: per-allocation host clock; verify rate/epoch.
- `market-host-clock-elapsed`: host time for unrecorded Market calls; compare
  actual clock rate/epoch. Four recorded `0x546A45` calls match through N = 637.
- `animal-registry-creation-order`: load order plus births matches zoom2
  N = 261; trace removals and empty-vector rebuild.
- `animal-spawn-missed-candidates`: unsaved center means unusable candidates;
  trace a successful birth from that state.
- `fresh-figure-heap-zero`: observed allocations were zeroed; trace reuse and
  compare Windows.
- `station-import-unique-warehouse`: N = 338 has one eligible warehouse;
  trace routing and registry order with multiple candidates.
- `stall-food-two-category-split`: N = 347 takes two loads of each food;
  trace other grades and imbalanced stocks. `stall-food-pickup-empty` assumes
  unbound selections find no food; trace those selections.
- `stall-companion-credit`: observed 100 units return to a same-quality bay;
  trace `0x4D2AF9` and Market+260 with mixed grades and partial capacity.
- Other assumptions: [SAV.md](docs/SAV.md#save-pair-fidelity-and-historical-hypotheses).
