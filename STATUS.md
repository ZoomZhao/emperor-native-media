# Status — ORIGINAL CITY FIDELITY

Stage 1/2: **59/59 recorded**, **56/59 default**; zoom2 N=32/50/100 varies with host clock.
Stage 3 score pending. Xiang1 N=1000 matches with scratch acknowledgment; five N=1000 references are unmeasured here.
Available Stage 3 comparisons: **160/165 recorded**, **99/165 default**; zoom3 uses four observed Market clocks.
Recorded zoom1/zoom2/zoom3/xiang3 match through N=800; xiang1 matches all available checks through N=1000.
Xiang2 N=102 differs in treasury/accounting after an unmodeled Accept choice.
Release build, focused tests, 1000- and 9792-update gates (6/6), and playback pass. Figure-scene awaits a decision.

## Current blocker and next step

Xiang1 first observed mismatch N=923: registry removal matches through N=1000. Trace original registry removal timing.
Xiang2 N=102 Accept effect remains outside the modeled choice path; obtain canonical inputs and model that path when in scope.
The full-year gate also required accepting both initial and offset debris cells during flame allocation.

## Open hypotheses

- `house-registry-lifecycle-removal`: 428C40 removes house at alive4/5→0; house 2 absent N=923. Trace timing.
- `immigration-inactive-registered-house`: 4ADAB0 sees alive4 house 1; 4ADE10 admits six at N=821. Trace other removals.
- `reused-house-registry-removal`: 42D70E removes replaced house; trace destructor and N=871 capacity.
- `destroyed-building-slot-unreserved`: 5EF4F0 leaves destroyed slot 5 reusable at N=790; trace reservation.
- `trader-station-no-eligible-goods`: 5DB80F/5DB837 return zero at zoom2 N=706; verify other trade policies.
- `house6-road-virtual`: type 6 shares type 7 road virtual; house (32,38) downgraded in place. Trace 4BA580/4BA370.
- `trader-export-limit-no-candidate`: capped resource has no candidate; trace 5DE6A0 at N=9553 refusal.
- `flame-speed3-clock-eligible`: speed-3 flames advance each update; flag set N=638–643. Trace longer timing.
- `farmer-host-clock-elapsed`: per-allocation host clock; verify rate/epoch against original reads.
- `market-host-clock-elapsed`: host clock for unrecorded calls; four 546A45 reads match through N=637. Verify rate/epoch.
- `animal-registry-creation-order`: load order plus births matches zoom2 N=261; trace removals/rebuild.
- `animal-spawn-missed-candidates`: unsaved center implies unusable candidates; trace a successful birth.
- `fresh-figure-heap-zero`: observed allocations zeroed; trace reuse and compare Windows.
- `station-import-unique-warehouse`: N=338 has one eligible warehouse; trace routing with multiple candidates.
- `station-cargo-permission-denied`: 443BA0/443C00 rejects unbound cargo; verify permissions and allocations.
- `trader-station-offers-goods`: 5DB640 finds a trade in the modeled case; verify other eligibility states.
- `stall-food-two-category-split`: N=347 takes two loads each; trace other grades and imbalanced stocks.
- `stall-food-pickup-empty`: unbound selections find no food; trace those selections.
- `stall-companion-credit`: 100 units return to same-quality bay; trace 4D2AF9/Market+260 with mixed grades.
- Other assumptions: [SAV.md](docs/SAV.md#save-pair-fidelity-and-historical-hypotheses).
