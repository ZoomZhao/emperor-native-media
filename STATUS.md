# Status — ORIGINAL CITY FIDELITY

Stage 1/2: **59/59 recorded**, **56/59 default** in the latest run; zoom2
N = 32, 50 and 100 vary with the unrecorded clock. Stage 3 baseline: **0/6**.

- zoom1, zoom2, zoom3, xiang3: match through N = 800.
- xiang1: N = 812 matches with flame and slot-reservation hypotheses;
  N = 825 differs after the stale-house refusal was closed.
- xiang2: N = 102 differs after an unmodeled player Accept choice.

Zoom3 uses four observed Market clocks. Release 1,000-update and full-year
gates: **6/6**. Playback passes; figure-scene awaits a decision.

## Current blocker and next step

Xiang1 matches N = 812 and differs at N = 825: arrivals 0/6, unplaced
12/0 (port/original), random delta 1. Trace the first write in N = 813–825.

## Open hypotheses

- `reused-house-registry-removal`: 42D70E removes a replaced house from the
  5177B0 registry; trace the destructor and compare the N = 871 capacity pass.
- `destroyed-building-slot-unreserved`: 5EF4F0 does not reserve destroyed
  slot 5; N = 790 matches. Trace its reservation state across other removals.
- `trader-station-no-eligible-goods`: no modeled export or import candidate
  means no station. `0x5DB80F`/`0x5DB837` returned zero at zoom2 N = 706;
  verify the mapping for other trade policies.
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
