# Status — ORIGINAL CITY FIDELITY

Stage 1/2: **59/59 recorded**, **56/59 default** in the latest run; zoom2
N = 32, 50 and 100 vary with the unrecorded clock. Stage 3 baseline: **0/6**.
Archived Stage 3 replay: 19/30 recorded-farmer, 15/30 default; Market-clock
logs and dialog replay are incomplete, so this is not a recorded-input score.

- zoom1, zoom2, zoom3, xiang3: match through N = 800.
- xiang1: N = 900 matches with flame, slot and house-registry hypotheses;
  N = 950 differs.
- xiang2: N = 102 differs after an unmodeled player Accept choice.

Zoom3 uses four observed Market clocks. Release 1,000-update and full-year
gates: **6/6**. Figure-scene passes in Release and UBSan with saved stall
parents and original-derived callback expectations below.

## Current blocker and next step

Xiang1 N = 820 matched; retained-house admission fixes N = 821 and matches
through N = 900. N = 950 differs; the N = 925 reference is running.

## Open hypotheses

- `scene-original-callback-aggregate`: farmer wait 4CC725/4CC936, inspector road 4CD41A and entertainer return 48B9B0/51D31B explain stale rows in A/B runs; verify the scene-only timeline in the EXE.
- `pheasant-herd-late-timeline`: 0ec49bc matches 59F48D..496; source 3 refuses at N525 slot 285; seeded N500 changes from three old-branch draws to zero. Verify the later sequence in the EXE.
- `immigration-inactive-registered-house`: 4ADAB0 sees house 1 alive4; 4ADE10 admits six at N821. Trace retention after other removals.
- `reused-house-registry-removal`: 42D70E removes a replaced house from registry 5177B0; trace destructor and N871 capacity.
- `destroyed-building-slot-unreserved`: 5EF4F0 does not reserve destroyed slot 5; N790 matches. Trace other removals.
- `trader-station-no-eligible-goods`: no modeled candidate means no station; 5DB80F/5DB837 returned zero at zoom2 N706. Verify other policies.
- `house6-road-virtual`: type 6 shares type 7 road virtual after downgrade at (32,38); trace 4BA580/4BA370.
- `trader-export-limit-no-candidate`: per-resource sale limit leaves no export candidate; trace 5DE6A0 at N9553.
- `flame-speed3-clock-eligible`: speed-3 flames advance each update; flag set at N638–643. Trace longer runs.
- `farmer-host-clock-elapsed`: per-allocation host clock; verify rate and epoch.
- `market-host-clock-elapsed`: host time for unrecorded Market calls; four 546A45 reads match through N637. Verify rate and epoch.
- `animal-registry-creation-order`: load order plus births matches zoom2 N261; trace removals and vector rebuild.
- `animal-spawn-missed-candidates`: unsaved center means unusable candidates; trace a successful birth.
- `fresh-figure-heap-zero`: observed allocations were zeroed; trace reuse and compare Windows.
- `station-import-unique-warehouse`: N338 has one eligible warehouse; trace multiple candidates and registry order.
- `stall-food-two-category-split`: N347 takes two loads per food; trace other grades/stocks. `stall-food-pickup-empty`: unbound selections find no food; trace them.
- `stall-companion-credit`: observed 100 units return to a same-quality bay; trace 4D2AF9 and Market+260 with mixed grades and partial capacity.
- Other assumptions: [SAV.md](docs/SAV.md#save-pair-fidelity-and-historical-hypotheses).
