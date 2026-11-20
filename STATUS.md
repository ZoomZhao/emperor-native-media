# Status — ORIGINAL CITY FIDELITY

| Save | Stage 1/2, recorded | Stage 3 observations |
|---|---|---|
| zoom1 | pass | matches through N = 800 |
| zoom2 | pass | N = 436 matches; N = 450 has a frame mismatch |
| zoom3 | pass | N = 450 has a frame mismatch; N = 500* matches |
| xiang1 | pass | N = 637 matches; N = 638 differs |
| xiang2 | pass | N = 102 differs after unmodeled Accept |
| xiang3 | pass | matches through N = 800 |

Recorded Stage 1/2: **59/59** references. Default clocks: **57/59** in the
latest run; zoom2 N = 32 and 50 differ, and N = 100 failed in prior runs.
Stage 3 baseline at N = 1000 was **0/6**. *Zoom3 uses four observed Market
clocks. Release 1,000-update gate is **6/6** and playback passed; the full-year
gate was **5/6** after a zoom3 projectile refusal at N = 5852; a fix is
under test.

## Current blocker

School walker 1996 wrote category 3 at update 210 (`0x4EACD0→0x4B9491`),
but the port skipped it. This made walker 1636 turn incorrectly at update 436;
N = 436 now matches. The N = 5852 projectile refused another Hunter in its target cell.
`0x5E6326` selects the first figure, then the zero Hunter relation skips
impact; the port fix and full-year rerun are under test.
Both zoom saves have a type-29 frame mismatch at N = 450. Xiang2's treasury/accounting change
follows an unmodeled player choice. The known figure-scene refusal expectation
awaits a user decision.

## Open hypotheses and next step

- `farmer-host-clock-elapsed`: per-allocation host clocks approximate the
  original; compare the actual clock rate and epoch. Recorded replay is checked.
- `animal-registry-creation-order`: load order plus appended births matches
  zoom2 N = 261; trace removals and empty-vector rebuild.
- `animal-spawn-missed-candidates`: without a saved center, candidates are
  assumed unusable; trace a successful birth from that state.
- `fresh-figure-heap-zero`: the reference allocator zeroed observed figures;
  trace heap reuse and compare Windows.
- `station-import-unique-warehouse`: N = 338 has one eligible reachable
  warehouse; verify registry and route tie order with multiple sources.
- `stall-food-two-category-split`: N = 347 takes two loads of each of two
  foods; trace other grades and imbalanced stock. `stall-food-pickup-empty`
  assumes unbound selections find no food; trace those selections.
- `stall-companion-credit`: 100 units return to a same-quality Market bay;
  trace `0x4D2AF9` and Market+260 for mixed grades and partial capacity.
- `market-host-clock-elapsed`: unrecorded clocks use host elapsed time; four
  recorded `0x546A45` values match through N = 500.
- Other assumptions remain in [SAV.md](docs/SAV.md#save-pair-fidelity-and-historical-hypotheses).

Clear the N = 5852 projectile refusal and rerun the full-year gate, then
locate the first type-29 frame divergence.
